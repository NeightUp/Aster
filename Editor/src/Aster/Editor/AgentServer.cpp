#include "Aster/Editor/AgentServer.h"
#include "Aster/Scene/SceneSerializer.h"
#include <atomic>
#include <deque>
#include <future>
#include <httplib.h>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

namespace Aster
{
	namespace
	{
		// httplib calls enqueue/on_idle on its listener thread. Keep Stop there:
		// closing a socket concurrently with Windows WSAPoll can raise
		// STATUS_INVALID_HANDLE. The fixed worker and socket queue bounds remain.
		class AgentTaskQueue final : public httplib::TaskQueue
		{
		public:
			explicit AgentTaskQueue(std::function<void()> pollStop) : m_PollStop(std::move(pollStop))
			{
			}
			bool enqueue(std::function<void()> task) override
			{
				m_PollStop();
				return m_Workers.enqueue(std::move(task));
			}
			void shutdown() override
			{
				m_Workers.shutdown();
			}
			void on_idle() override
			{
				m_PollStop();
			}

		private:
			std::function<void()> m_PollStop;
			httplib::ThreadPool m_Workers{4, 4, 8};
		};

		std::string TransportError(std::string_view code)
		{
			return nlohmann::json{{"version", 1}, {"id", nullptr}, {"ok", false}, {"error", {{"code", code}}}}.dump();
		}
		bool Matches(std::string_view supplied, std::string_view expected)
		{
			if (supplied.size() != expected.size())
				return false;
			unsigned int difference = 0;
			for (size_t index = 0; index < supplied.size(); ++index)
				difference |= static_cast<unsigned char>(supplied[index]) ^ static_cast<unsigned char>(expected[index]);
			return difference == 0;
		}
	}

	class AgentServer::Impl
	{
	public:
		explicit Impl(const AgentServerSettings& settings)
			: m_Owner(std::this_thread::get_id()), m_Timeout(settings.RequestTimeout)
		{
			if (settings.Token.size() != 64 ||
				settings.Token.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
				throw std::invalid_argument("Agent token must contain 64 random hexadecimal digits");
			if (m_Timeout.count() < 1 || m_Timeout.count() > 30000)
				throw std::invalid_argument("Agent timeout must be in [1,30000] milliseconds");
			m_Authorization = "Bearer " + settings.Token;
			m_Server.new_task_queue = [this]
			{
				return new AgentTaskQueue(
					[this]
					{
						if (m_Stopping)
							m_Server.stop();
					});
			};
			// Poll the stop flag even without traffic, on every supported platform.
			m_Server.set_keep_alive_parking(false).set_idle_interval(0, 10000);
			m_Server.set_payload_max_length(SceneSerializer::MaxDocumentBytes)
				.set_read_timeout(2)
				.set_write_timeout(2)
				.set_keep_alive_max_count(1);
			m_Server.Post("/v1/command",
						  [this](const httplib::Request& request, httplib::Response& response,
								 const httplib::ContentReader& reader) { Handle(request, response, reader); });
			const int port = settings.Port ? (m_Server.bind_to_port("127.0.0.1", settings.Port) ? settings.Port : -1)
										   : m_Server.bind_to_any_port("127.0.0.1");
			if (port <= 0 || port > 65535)
				throw std::runtime_error("Cannot bind the editor agent loopback port");
			m_Port = static_cast<uint16_t>(port);
			try
			{
				m_Thread = std::thread(
					[this]
					{
						try
						{
							if (!m_Server.listen_after_bind())
								m_Failed = true;
						}
						catch (...)
						{
							m_Failed = true;
						}
					});
				const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
				while (!m_Server.is_running() && !m_Failed && std::chrono::steady_clock::now() < deadline)
					std::this_thread::sleep_for(std::chrono::milliseconds(1));
				if (!m_Server.is_running() || m_Failed)
					throw std::runtime_error("Editor agent listener did not start");
			}
			catch (...)
			{
				Stop();
				throw;
			}
		}
		~Impl()
		{
			Stop();
		}
		uint16_t GetPort() const
		{
			return m_Port;
		}
		size_t GetPendingRequestCount() const
		{
			std::lock_guard lock(m_Mutex);
			return m_Jobs.size();
		}

		void Stop()
		{
			std::deque<std::shared_ptr<Job>> jobs;
			{
				std::lock_guard lock(m_Mutex);
				m_Stopping = true;
				jobs.swap(m_Jobs);
				m_QueuedBytes = 0;
			}
			for (const auto& job : jobs)
			{
				auto expected = State::Pending;
				if (job->Status.compare_exchange_strong(expected, State::Expired))
					job->Promise.set_value({503, TransportError("shutdown")});
			}
			if (m_Thread.joinable())
				m_Thread.join();
			// No listener can be polling now, including startup failure paths.
			m_Server.stop();
		}

		bool PumpOne(const std::function<std::string(std::string_view)>& handler)
		{
			if (std::this_thread::get_id() != m_Owner)
				throw std::logic_error("Agent commands must run on the editor thread");
			if (m_Stopping)
				return false;
			if (m_Failed)
				throw std::runtime_error("Editor agent listener failed");
			for (;;)
			{
				std::shared_ptr<Job> job;
				{
					std::lock_guard lock(m_Mutex);
					if (m_Stopping || m_Jobs.empty())
						return false;
					job = std::move(m_Jobs.front());
					m_Jobs.pop_front();
					m_QueuedBytes -= job->Body.size();
				}
				auto expected = State::Pending;
				if (std::chrono::steady_clock::now() >= job->Deadline)
				{
					if (job->Status.compare_exchange_strong(expected, State::Expired))
						job->Promise.set_value({504, TransportError("timeout_not_executed")});
					continue;
				}
				if (!job->Status.compare_exchange_strong(expected, State::Running))
					continue;
				Reply reply{200, {}};
				try
				{
					reply.Body = handler(job->Body);
					if (reply.Body.size() > SceneSerializer::MaxDocumentBytes + 65536)
						throw std::runtime_error("Agent response exceeds limit");
				}
				catch (const std::exception&)
				{
					reply = {500, TransportError("internal_error")};
				}
				job->Promise.set_value(std::move(reply));
				job->Status = State::Done;
				return true;
			}
		}

	private:
		enum class State
		{
			Pending,
			Running,
			Expired,
			Done
		};
		struct Reply
		{
			int Status;
			std::string Body;
		};
		struct Job
		{
			std::string Body;
			std::promise<Reply> Promise;
			std::atomic<State> Status{State::Pending};
			std::chrono::steady_clock::time_point Deadline;
		};
		void Handle(const httplib::Request& request, httplib::Response& response, const httplib::ContentReader& reader)
		{
			auto send = [&](int status, std::string body)
			{
				response.status = status;
				response.set_content(std::move(body), "application/json");
				response.set_header("Cache-Control", "no-store");
				response.set_header("Connection", "close");
			};
			if (request.has_header("Origin") || request.get_header_value_count("Authorization") != 1 ||
				!Matches(request.get_header_value("Authorization"), m_Authorization) ||
				request.get_header_value_count("Host") != 1 ||
				(request.get_header_value("Host") != "127.0.0.1:" + std::to_string(m_Port) &&
				 !(m_Port == 80 && request.get_header_value("Host") == "127.0.0.1")))
			{
				send(403, TransportError("unauthorized"));
				return;
			}
			const auto contentType = request.get_header_value("Content-Type");
			if (request.get_header_value_count("Content-Type") != 1 ||
				(contentType != "application/json" && contentType != "application/json; charset=utf-8") ||
				request.has_header("Content-Encoding"))
			{
				send(415, TransportError("unsupported_content_type"));
				return;
			}
			std::string body;
			const auto readDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
			if (!reader(
					[&](const char* data, size_t size)
					{
						if (m_Stopping || std::chrono::steady_clock::now() >= readDeadline ||
							size > SceneSerializer::MaxDocumentBytes - body.size())
							return false;
						body.append(data, size);
						return true;
					}))
			{
				send(response.status == 413 ? 413 : 408, TransportError("request_body_rejected"));
				return;
			}
			auto job = std::make_shared<Job>();
			job->Body = std::move(body);
			job->Deadline = std::chrono::steady_clock::now() + m_Timeout;
			auto result = job->Promise.get_future();
			{
				std::lock_guard lock(m_Mutex);
				if (m_Stopping || m_Jobs.size() >= 8 || job->Body.size() > 32 * 1024 * 1024 - m_QueuedBytes)
				{
					send(503, TransportError("queue_full_or_stopping"));
					return;
				}
				m_Jobs.push_back(job);
				m_QueuedBytes += job->Body.size();
			}
			if (result.wait_until(job->Deadline) != std::future_status::ready)
			{
				auto expected = State::Pending;
				const bool cancelled = job->Status.compare_exchange_strong(expected, State::Expired);
				send(504, TransportError(cancelled ? "timeout_not_executed" : "execution_status_unknown"));
				return;
			}
			auto reply = result.get();
			send(reply.Status, std::move(reply.Body));
		}
		httplib::Server m_Server;
		std::thread m_Thread;
		std::thread::id m_Owner;
		std::chrono::milliseconds m_Timeout;
		std::string m_Authorization;
		uint16_t m_Port = 0;
		mutable std::mutex m_Mutex;
		std::deque<std::shared_ptr<Job>> m_Jobs;
		size_t m_QueuedBytes = 0;
		std::atomic<bool> m_Stopping{false};
		std::atomic<bool> m_Failed{false};
	};

	AgentServer::AgentServer(const AgentServerSettings& settings) : m_Impl(std::make_unique<Impl>(settings))
	{
	}
	AgentServer::~AgentServer() = default;
	uint16_t AgentServer::GetPort() const
	{
		return m_Impl->GetPort();
	}
	size_t AgentServer::GetPendingRequestCount() const
	{
		return m_Impl->GetPendingRequestCount();
	}
	bool AgentServer::PumpOne(const std::function<std::string(std::string_view)>& handler)
	{
		return m_Impl->PumpOne(handler);
	}
	void AgentServer::Stop()
	{
		m_Impl->Stop();
	}
}
