#pragma once
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <functional>
#include <memory>
#include <string_view>

namespace Aster
{
	class AudioWorld;
	class InputState;
	class GameStorage;
	// Root-confined text read, at most 1 MiB, with truncation/growth detection.
	std::string LoadScriptSource(const std::filesystem::path& root, std::string_view asset);
	// Single-threaded. Scene, optional physics/audio worlds and input must outlive this object.
	// Providers return UTF-8 Lua source and must not mutate/reenter the world.
	class ScriptWorld
	{
	public:
		using SourceProvider = std::function<std::string(std::string_view)>;
		using PrefabProvider = std::function<std::unique_ptr<Scene>(std::string_view)>;
		ScriptWorld(Scene& scene, SourceProvider source, PhysicsWorld* physics = nullptr, PrefabProvider prefab = {},
					AudioWorld* audio = nullptr, const InputState* input = nullptr,
					const GameStorage* storage = nullptr);
		~ScriptWorld(); // Releases VMs only; Stop explicitly runs OnDestroy callbacks.
		ScriptWorld(const ScriptWorld&) = delete;
		ScriptWorld& operator=(const ScriptWorld&) = delete;
		void Step(); // OnCreate, OnUpdate(self, 1/60), then removed-entity OnDestroy.
		void Stop(); // Idempotent; attempts every OnDestroy before reporting failure.
		size_t GetInstanceCount() const;

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
