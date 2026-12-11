#pragma once

#include <iostream>
#include <nvrhi/nvrhi.h>
#include <stdexcept>

namespace Aster
{
	// NVRHI holds a self-reference while recording. Even an interrupted recording
	// must be closed and submitted to release its resources. Callers propagate the
	// original failure; partial work is never presented as a successful frame.
	class CommandRecording
	{
	public:
		CommandRecording(nvrhi::IDevice* device, nvrhi::ICommandList* commands) : m_Device(device), m_Commands(commands)
		{
			if (!device || !commands)
				throw std::invalid_argument("Invalid command recording");
			commands->open();
		}
		~CommandRecording()
		{
			if (!m_Active)
				return;
			try
			{
				Submit();
				m_Device->waitForIdle();
				m_Device->runGarbageCollection();
			}
			catch (const std::exception& error)
			{
				std::cerr << "Interrupted graphics recording cleanup: " << error.what() << '\n';
			}
		}
		CommandRecording(const CommandRecording&) = delete;
		CommandRecording& operator=(const CommandRecording&) = delete;
		void Close()
		{
			m_Commands->close();
			m_Closed = true;
		}
		// Returns NVRHI's queue-local submission ID for completion tracking.
		uint64_t Submit()
		{
			if (!m_Closed)
				Close();
			const uint64_t submission = m_Device->executeCommandList(m_Commands);
			m_Active = false;
			return submission;
		}

	private:
		nvrhi::IDevice* m_Device;
		nvrhi::CommandListHandle m_Commands;
		bool m_Closed = false;
		bool m_Active = true;
	};
}
