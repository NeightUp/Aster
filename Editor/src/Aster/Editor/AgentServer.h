#pragma once
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace Aster
{
	struct AgentServerSettings
	{
		uint16_t Port = 0;
		// Caller-generated, cryptographically random 256-bit token as 64 hex digits.
		std::string Token;
		std::chrono::milliseconds RequestTimeout{5000};
	};

	// Opt-in IPv4 loopback transport. Construct, pump, stop and destroy on the editor
	// thread; workers never access scene state. A timed-out pending command cannot
	// execute later. A timeout after execution starts requires state resynchronization.
	class AgentServer
	{
	public:
		explicit AgentServer(const AgentServerSettings& settings);
		~AgentServer();
		AgentServer(const AgentServer&) = delete;
		AgentServer& operator=(const AgentServer&) = delete;
		uint16_t GetPort() const;
		size_t GetPendingRequestCount() const;
		bool PumpOne(const std::function<std::string(std::string_view)>& handler);
		void Stop();

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
