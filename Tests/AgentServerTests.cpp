#include "Aster/Editor/AgentServer.h"
#include <array>
#include <future>
#include <httplib.h>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>
#include <source_location>
#include <thread>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Agent transport check failed at line " + std::to_string(location.line()));
	}
	struct Response
	{
		int Status;
		std::string Body;
	};
	Response Send(uint16_t port, httplib::Headers headers, std::string type = "application/json",
				  std::string body = "{\"test\":true}")
	{
		httplib::Client client("127.0.0.1", port);
		client.set_connection_timeout(1);
		client.set_read_timeout(3);
		client.set_write_timeout(1);
		client.set_max_timeout(4000);
		auto result = client.Post("/v1/command", headers, body, type);
		if (!result)
			throw std::runtime_error("Agent transport client failed: " + httplib::to_string(result.error()));
		return {result->status, result->body};
	}
	template <typename Predicate>
	void Wait(Predicate&& ready)
	{
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
		while (!ready())
		{
			if (std::chrono::steady_clock::now() > deadline)
				throw std::runtime_error("Agent transport test timed out");
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
	}

	void ConcurrentDispatch(const std::string& token, const httplib::Headers& authorized)
	{
		Aster::AgentServer server({0, token});
		const auto port = server.GetPort();
		const auto owner = std::this_thread::get_id();
		for (int round = 0; round < 2; ++round)
		{
			std::array<std::future<Response>, 4> requests;
			for (size_t index = 0; index < requests.size(); ++index)
				requests[index] = std::async(
					std::launch::async, [&, index]
					{ return Send(port, authorized, "application/json", nlohmann::json{{"sequence", index}}.dump()); });
			// Hold every worker at its owner-thread handoff before dispatch starts.
			Wait([&] { return server.GetPendingRequestCount() == requests.size(); });
			std::array<bool, 4> seen{};
			for (size_t index = 0; index < requests.size(); ++index)
				Check(server.PumpOne(
					[&](std::string_view body)
					{
						Check(std::this_thread::get_id() == owner);
						const auto sequence = nlohmann::json::parse(body).at("sequence").get<size_t>();
						Check(sequence < seen.size() && !seen[sequence]);
						seen[sequence] = true;
						if (round == 0 && sequence == 2)
							throw std::runtime_error("Intentional command failure");
						return std::string(body);
					}));
			for (size_t index = 0; index < requests.size(); ++index)
			{
				const auto response = requests[index].get();
				const auto body = nlohmann::json::parse(response.Body);
				Check(seen[index]);
				if (round == 0 && index == 2)
					Check(response.Status == 500 && body.at("error").at("code") == "internal_error");
				else
					Check(response.Status == 200 && body.at("sequence") == index);
			}
			Check(server.GetPendingRequestCount() == 0);
		}
	}
	void ConcurrentShutdown(const std::string& token, const httplib::Headers& authorized)
	{
		for (int round = 0; round < 8; ++round)
		{
			// Destroy the server before joining clients even on a failed check.
			std::array<std::future<Response>, 4> requests;
			auto server = std::make_unique<Aster::AgentServer>(Aster::AgentServerSettings{0, token});
			const auto port = server->GetPort();
			for (auto& request : requests)
				request = std::async(std::launch::async, [&, port] { return Send(port, authorized); });
			Wait([&] { return server->GetPendingRequestCount() == requests.size(); });
			if (round % 2 == 0)
			{
				server->Stop();
				Check(server->GetPendingRequestCount() == 0);
				bool executed = false;
				Check(!server->PumpOne(
					[&](std::string_view)
					{
						executed = true;
						return "{}";
					}));
				Check(!executed);
				server->Stop();
			}
			else
				server.reset();
			for (auto& request : requests)
			{
				const auto response = request.get();
				Check(response.Status == 503 &&
					  nlohmann::json::parse(response.Body).at("error").at("code") == "shutdown");
			}
		}
	}
	void IdleListenerShutdown(const std::string& token)
	{
		for (int round = 0; round < 32; ++round)
		{
			auto server = std::make_unique<Aster::AgentServer>(Aster::AgentServerSettings{0, token});
			Check(server->GetPort() > 0 && server->GetPendingRequestCount() == 0);
			// Cover both startup handoff and an already sleeping listener.
			if (round % 2 != 0)
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
			if (round % 4 < 2)
			{
				server->Stop();
				server->Stop();
			}
			else
				server.reset();
		}
	}
}

int main()
{
	try
	{
		const std::string token(64, 'a');
		const httplib::Headers authorized{{"Authorization", "Bearer " + token}};
		{
			bool rejected = false;
			try
			{
				Aster::AgentServer invalid({0, "short"});
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			Check(rejected);
		}
		Aster::AgentServer server({0, token});
		const auto port = server.GetPort();
		Check(port > 0 && Send(port, {}).Status == 403);
		Check(Send(port, {{"Authorization", "Bearer " + std::string(64, 'b')}}).Status == 403);
		Check(Send(port, {{"Authorization", "Bearer " + token}, {"Origin", "http://example.test"}}).Status == 403);
		Check(Send(port, {{"Authorization", "Bearer " + token}, {"Host", "example.test"}}).Status == 403);
		Check(Send(port, authorized, "text/plain").Status == 415);
		Check(Send(port, {{"Authorization", "Bearer " + token}, {"Content-Encoding", "gzip"}}).Status == 415);
		std::cerr << "Transport stage: authentication complete\n";
		int executions = 0;
		const auto owner = std::this_thread::get_id();
		auto request = std::async(std::launch::async, [&] { return Send(port, authorized); });
		Wait(
			[&]
			{
				server.PumpOne(
					[&](std::string_view body)
					{
						Check(std::this_thread::get_id() == owner && body == "{\"test\":true}");
						++executions;
						return "{\"ok\":true}";
					});
				return request.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready;
			});
		const auto response = request.get();
		Check(response.Status == 200 && nlohmann::json::parse(response.Body)["ok"] == true && executions == 1);
		Check(!server.PumpOne([](std::string_view) { return "{}"; }));
		auto wrongThread = std::async(std::launch::async,
									  [&]
									  {
										  try
										  {
											  server.PumpOne([](std::string_view) { return "{}"; });
										  }
										  catch (const std::logic_error&)
										  {
											  return true;
										  }
										  return false;
									  });
		Check(wrongThread.get());
		std::cerr << "Transport stage: dispatch complete\n";
		ConcurrentDispatch(token, authorized);
		std::cerr << "Transport stage: concurrent dispatch and failure recovery complete\n";
		ConcurrentShutdown(token, authorized);
		std::cerr << "Transport stage: concurrent explicit/destructor shutdown complete\n";
		IdleListenerShutdown(token);
		std::cerr << "Transport stage: idle explicit/destructor shutdown complete\n";
		{
			Aster::AgentServer expiring({0, token, std::chrono::milliseconds(100)});
			const auto expired = Send(expiring.GetPort(), authorized);
			Check(expired.Status == 504 &&
				  nlohmann::json::parse(expired.Body)["error"]["code"] == "timeout_not_executed");
			Check(!expiring.PumpOne(
					  [&](std::string_view)
					  {
						  ++executions;
						  return "{}";
					  }) &&
				  executions == 1);
		}
		{
			Aster::AgentServer stopping({0, token});
			std::cerr << "Transport stage: pending shutdown\n";
			const auto stoppingPort = stopping.GetPort();
			auto pending = std::async(std::launch::async, [&] { return Send(stoppingPort, authorized); });
			Wait([&] { return stopping.GetPendingRequestCount() == 1; });
			stopping.Stop();
			const auto stopped = pending.get();
			Check(stopped.Status == 503 && nlohmann::json::parse(stopped.Body)["error"]["code"] == "shutdown");
		}
		{
			Aster::AgentServer slow({0, token, std::chrono::milliseconds(1000)});
			std::cerr << "Transport stage: running timeout\n";
			const auto slowPort = slow.GetPort();
			auto running = std::async(std::launch::async, [&] { return Send(slowPort, authorized); });
			Wait([&] { return slow.GetPendingRequestCount() == 1; });
			Check(slow.PumpOne(
				[&](std::string_view)
				{
					++executions;
					std::this_thread::sleep_for(std::chrono::milliseconds(1500));
					return "{}";
				}));
			const auto timedOut = running.get();
			Check(timedOut.Status == 504 &&
				  nlohmann::json::parse(timedOut.Body)["error"]["code"] == "execution_status_unknown");
			Check(executions == 2);
		}
		server.Stop();
		std::cerr << "Transport stage: shutdown complete\n";
		server.Stop();
		std::cout
			<< "Agent authentication, origin/host checks, thread dispatch, timeout cancellation and shutdown passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
