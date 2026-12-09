#include "Aster/Scripting/ScriptWorld.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <lauxlib.h>
#include <limits>
#include <lua.h>
#include <lualib.h>
#include <map>

namespace Aster
{
	std::string LoadScriptSource(const std::filesystem::path& root, std::string_view asset)
	{
		auto path = ResolveAssetPath(root, asset);
		auto size = std::filesystem::file_size(path);
		if (size > 1024 * 1024)
			throw std::invalid_argument("Lua source exceeds 1 MiB");
		std::string source(static_cast<size_t>(size), '\0');
		std::ifstream input(path, std::ios::binary);
		if (!input.read(source.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::invalid_argument("Cannot read stable Lua source");
		return source;
	}
	class ScriptWorld::Impl
	{
	public:
		static constexpr size_t MaxMemory = 64 * 1024 * 1024, MaxStateMemory = 8 * 1024 * 1024;
		static constexpr size_t MaxSource = 1024 * 1024;
		struct Instance
		{
			Impl& Owner;
			Entity Handle;
			UUID ID;
			std::string Asset;
			lua_State* State = nullptr;
			size_t Memory = 0;
			int Module = LUA_NOREF;
			int Budget = 0;
			bool Created = false;
			~Instance()
			{
				if (State)
					lua_close(State);
			}
		};
		struct UserEntity
		{
			Entity Handle;
		};
		Impl(Scene& scene, SourceProvider source, PhysicsWorld* physics)
			: m_Scene(scene), m_Source(std::move(source)), m_Physics(physics)
		{
			if (!m_Source)
				throw std::invalid_argument("Script source provider is required");
		}
		static void* Allocate(void* context, void* pointer, size_t oldSize, size_t newSize)
		{
			auto& instance = *static_cast<Instance*>(context);
			if (!pointer)
				oldSize = 0; // Lua uses oldSize as a type tag for new objects.
			if (!newSize)
			{
				std::free(pointer);
				instance.Memory -= oldSize;
				instance.Owner.m_Memory -= oldSize;
				return nullptr;
			}
			if (newSize > oldSize && (newSize - oldSize > MaxStateMemory - instance.Memory ||
									  newSize - oldSize > MaxMemory - instance.Owner.m_Memory))
				return nullptr;
			auto* result = std::realloc(pointer, newSize);
			if (result)
			{
				instance.Memory = instance.Memory - oldSize + newSize;
				instance.Owner.m_Memory = instance.Owner.m_Memory - oldSize + newSize;
			}
			return result;
		}
		static Instance& Current(lua_State* state)
		{
			return **static_cast<Instance**>(lua_getextraspace(state));
		}
		static void Hook(lua_State* state, lua_Debug*)
		{
			auto& instance = Current(state);
			instance.Budget -= 1000;
			if (instance.Budget <= 0)
				luaL_error(state, "Script instruction budget exceeded");
		}
		static Entity Handle(lua_State* state, int index)
		{
			return static_cast<UserEntity*>(luaL_checkudata(state, index, "Aster.Entity"))->Handle;
		}
		static void PushEntity(lua_State* state, Entity entity)
		{
			auto* value = static_cast<UserEntity*>(lua_newuserdatauv(state, sizeof(UserEntity), 0));
			new (value) UserEntity{entity};
			luaL_setmetatable(state, "Aster.Entity");
		}
		static std::string String(lua_State* state, int index, size_t maximum = 4096)
		{
			if (lua_type(state, index) != LUA_TSTRING)
				throw std::invalid_argument("Expected a string");
			size_t size = 0;
			const char* value = lua_tolstring(state, index, &size);
			if (size > maximum)
				throw std::invalid_argument("Script string exceeds limit");
			return {value, size};
		}
		static float Number(lua_State* state, int index)
		{
			if (lua_type(state, index) != LUA_TNUMBER)
				throw std::invalid_argument("Expected a number");
			auto number = lua_tonumber(state, index);
			if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
				throw std::invalid_argument("Expected a finite float");
			return static_cast<float>(number);
		}
		static glm::vec3 Vector(lua_State* state, int first)
		{
			return {Number(state, first), Number(state, first + 1), Number(state, first + 2)};
		}
		static int PushVector(lua_State* state, glm::vec3 value)
		{
			lua_pushnumber(state, value.x);
			lua_pushnumber(state, value.y);
			lua_pushnumber(state, value.z);
			return 3;
		}
		template <int Operation>
		static int Dispatch(lua_State* state)
		{
			try
			{
				return Execute<Operation>(state);
			}
			catch (const std::exception& error)
			{
				return luaL_error(state, "%s", error.what());
			}
		}
		template <int Operation>
		static int Execute(lua_State* state)
		{
			auto& instance = Current(state);
			auto& owner = instance.Owner;
			auto& scene = owner.m_Scene;
			if constexpr (Operation == 18)
			{
				lua_pushboolean(state, Handle(state, 1) == Handle(state, 2));
				return 1;
			}
			else if constexpr (Operation == 0) // Aster.CreateEntity
			{
				owner.RequireMutation();
				if (scene.GetEntityCount() >= SceneSerializerLimit)
					throw std::invalid_argument("Scene entity limit exceeded");
				auto name = String(state, 1);
				// Allocate the return userdata before creating the engine entity.
				PushEntity(state, {});
				auto entity = scene.CreateEntity(std::move(name));
				static_cast<UserEntity*>(lua_touserdata(state, -1))->Handle = entity;
				return 1;
			}
			else if constexpr (Operation == 1) // FindEntity
			{
				auto entity = scene.FindEntity(UUID::Parse(String(state, 1)));
				if (scene.IsAlive(entity))
					PushEntity(state, entity);
				else
					lua_pushnil(state);
				return 1;
			}
			else if constexpr (Operation == 2) // GetEntities
			{
				auto entities = scene.GetEntities();
				if (entities.size() > SceneSerializerLimit)
					throw std::invalid_argument("Scene entity limit exceeded");
				lua_createtable(state, static_cast<int>(entities.size()), 0);
				lua_Integer index = 1;
				for (auto entity : entities)
				{
					PushEntity(state, entity);
					lua_rawseti(state, -2, index++);
				}
				return 1;
			}
			else
			{
				auto entity = Handle(state, 1);
				if constexpr (Operation == 3)
				{
					lua_pushboolean(state, scene.IsAlive(entity));
					return 1;
				}
				if (!scene.IsAlive(entity))
					throw std::invalid_argument("Script entity is stale or foreign");
				if constexpr (Operation == 4)
				{
					owner.RequireMutation();
					scene.DestroyEntity(entity);
					return 0;
				}
				else if constexpr (Operation == 5)
				{
					auto id = scene.GetUUID(entity).ToString();
					lua_pushlstring(state, id.data(), id.size());
					return 1;
				}
				else if constexpr (Operation == 6)
				{
					const auto name = scene.GetComponent<TagComponent>(entity).Tag;
					lua_pushlstring(state, name.data(), name.size());
					return 1;
				}
				else if constexpr (Operation == 7)
				{
					owner.RequireMutation();
					auto name = String(state, 2);
					if (scene.HasComponent<TagComponent>(entity))
						scene.GetComponent<TagComponent>(entity).Tag = std::move(name);
					else
						scene.AddComponent<TagComponent>(entity, std::move(name));
					return 0;
				}
				else if constexpr (Operation >= 8 && Operation <= 13)
				{
					TransformComponent transform = scene.HasComponent<TransformComponent>(entity)
													   ? scene.GetComponent<TransformComponent>(entity)
													   : TransformComponent{};
					if constexpr (Operation == 8)
						return PushVector(state, transform.Position);
					else if constexpr (Operation == 10)
						return PushVector(state, transform.Scale);
					else if constexpr (Operation == 12)
					{
						lua_pushnumber(state, transform.Rotation.w);
						lua_pushnumber(state, transform.Rotation.x);
						lua_pushnumber(state, transform.Rotation.y);
						lua_pushnumber(state, transform.Rotation.z);
						return 4;
					}
					else
					{
						owner.RequireMutation();
						if constexpr (Operation == 9)
							transform.Position = Vector(state, 2);
						else if constexpr (Operation == 11)
							transform.Scale = Vector(state, 2);
						else
							transform.Rotation = {Number(state, 2), Number(state, 3), Number(state, 4),
												  Number(state, 5)};
						(void)transform.GetMatrix();
						if (scene.HasComponent<TransformComponent>(entity))
						{
							auto previous = scene.GetComponent<TransformComponent>(entity);
							scene.GetComponent<TransformComponent>(entity) = transform;
							try
							{
								(void)PreparePhysicsBodies(scene);
							}
							catch (...)
							{
								scene.GetComponent<TransformComponent>(entity) = previous;
								throw;
							}
						}
						else
							scene.AddComponent<TransformComponent>(entity, transform);
						return 0;
					}
				}
				else
				{
					if (!owner.m_Physics)
						throw std::invalid_argument("Physics world is unavailable");
					owner.RequireMutation();
					owner.m_Physics->Synchronize();
					if constexpr (Operation == 14)
						return PushVector(state, owner.m_Physics->GetLinearVelocity(entity));
					else if constexpr (Operation == 15)
						owner.m_Physics->SetLinearVelocity(entity, Vector(state, 2));
					else if constexpr (Operation == 16)
						owner.m_Physics->AddImpulse(entity, Vector(state, 2));
					else
						owner.m_Physics->MoveKinematic(
							entity, Vector(state, 2),
							{Number(state, 5), Number(state, 6), Number(state, 7), Number(state, 8)});
					return 0;
				}
			}
		}
		static int Initialize(lua_State* state)
		{
			for (auto [name, open] : std::array<std::pair<const char*, lua_CFunction>, 5>{{{"_G", luaopen_base},
																						   {"math", luaopen_math},
																						   {"table", luaopen_table},
																						   {"string", luaopen_string},
																						   {"utf8", luaopen_utf8}}})
			{
				luaL_requiref(state, name, open, 1);
				lua_pop(state, 1);
			}
			for (const char* name :
				 {"load", "loadfile", "dofile", "collectgarbage", "print", "warn", "pcall", "xpcall"})
			{
				lua_pushnil(state);
				lua_setglobal(state, name);
			}
			luaL_newmetatable(state, "Aster.Entity");
			lua_pushvalue(state, -1);
			lua_setfield(state, -2, "__index");
			lua_pushliteral(state, "Aster.Entity");
			lua_setfield(state, -2, "__metatable");
			const luaL_Reg methods[]{{"__eq", Dispatch<18>},
									 {"IsAlive", Dispatch<3>},
									 {"Destroy", Dispatch<4>},
									 {"GetUUID", Dispatch<5>},
									 {"GetName", Dispatch<6>},
									 {"SetName", Dispatch<7>},
									 {"GetPosition", Dispatch<8>},
									 {"SetPosition", Dispatch<9>},
									 {"GetScale", Dispatch<10>},
									 {"SetScale", Dispatch<11>},
									 {"GetRotation", Dispatch<12>},
									 {"SetRotation", Dispatch<13>},
									 {"GetLinearVelocity", Dispatch<14>},
									 {"SetLinearVelocity", Dispatch<15>},
									 {"AddImpulse", Dispatch<16>},
									 {"MoveKinematic", Dispatch<17>},
									 {nullptr, nullptr}};
			luaL_setfuncs(state, methods, 0);
			lua_pop(state, 1);
			lua_newtable(state);
			const luaL_Reg engine[]{{"CreateEntity", Dispatch<0>},
									{"FindEntity", Dispatch<1>},
									{"GetEntities", Dispatch<2>},
									{nullptr, nullptr}};
			luaL_setfuncs(state, engine, 0);
			lua_setglobal(state, "Aster");
			return 0;
		}
		void RequireMutation() const
		{
			if (!m_InCallback)
				throw std::invalid_argument("Scene changes require a lifecycle callback");
		}
		[[noreturn]] static void Failure(Instance& instance, std::string_view phase)
		{
			const char* error =
				lua_type(instance.State, -1) == LUA_TSTRING ? lua_tostring(instance.State, -1) : nullptr;
			throw std::runtime_error(
				"Script " + instance.ID.ToString() + " (" + instance.Asset + ") " + std::string(phase) + ": " +
				(error ? std::string(error, std::min<size_t>(std::strlen(error), 4096)) : "Lua failure"));
		}
		static int StoreModule(lua_State* state)
		{
			if (!lua_istable(state, 1))
				return luaL_error(state, "Lua script must return a lifecycle table");
			for (const char* callback : {"OnCreate", "OnUpdate", "OnDestroy"})
			{
				lua_pushstring(state, callback);
				lua_rawget(state, 1);
				bool valid = lua_isnil(state, -1) || lua_isfunction(state, -1);
				lua_pop(state, 1);
				if (!valid)
					return luaL_error(state, "Lua lifecycle fields must be functions or nil");
			}
			lua_pushvalue(state, 1);
			Current(state).Module = luaL_ref(state, LUA_REGISTRYINDEX);
			return 0;
		}
		std::unique_ptr<Instance> Load(Entity entity, const std::string& asset)
		{
			auto source = m_Source(asset);
			if (source.size() > MaxSource)
				throw std::invalid_argument("Lua source exceeds 1 MiB");
			auto instance = std::make_unique<Instance>(*this, entity, m_Scene.GetUUID(entity), asset);
			instance->State = lua_newstate(Allocate, instance.get(), 0);
			if (!instance->State)
				throw std::runtime_error("Cannot allocate Lua state");
			auto* state = instance->State;
			*static_cast<Instance**>(lua_getextraspace(state)) = instance.get();
			lua_pushcfunction(state, Initialize);
			if (lua_pcall(state, 0, 0, 0) != LUA_OK)
				Failure(*instance, "initialization");
			instance->Budget = 1000000;
			lua_sethook(state, Hook, LUA_MASKCOUNT, 1000);
			if (luaL_loadbufferx(state, source.data(), source.size(), asset.c_str(), "t") != LUA_OK ||
				lua_pcall(state, 0, 1, 0) != LUA_OK)
				Failure(*instance, "load");
			lua_pushcfunction(state, StoreModule);
			lua_insert(state, -2);
			if (lua_pcall(state, 1, 0, 0) != LUA_OK)
				Failure(*instance, "module");
			return instance;
		}
		static int Invoke(lua_State* state)
		{
			auto& instance = Current(state);
			const char* callback = static_cast<const char*>(lua_touserdata(state, 1));
			lua_rawgeti(state, LUA_REGISTRYINDEX, instance.Module);
			lua_pushstring(state, callback);
			lua_rawget(state, -2);
			if (lua_isnil(state, -1))
				return 0;
			if (!lua_isfunction(state, -1))
				return luaL_error(state, "Lifecycle callback is no longer a function");
			PushEntity(state, instance.Handle);
			lua_pushnumber(state, FixedStepClockDelta);
			lua_call(state, 2, 0);
			return 0;
		}
		void Call(Instance& instance, const char* callback)
		{
			auto* state = instance.State;
			lua_settop(state, 0);
			instance.Budget = 1000000;
			lua_pushcfunction(state, Invoke);
			lua_pushlightuserdata(state, const_cast<char*>(callback));
			m_InCallback = true;
			int result = lua_pcall(state, 1, 0, 0);
			m_InCallback = false;
			if (result != LUA_OK)
				Failure(instance, callback);
		}
		void Cleanup()
		{
			for (auto position = m_Instances.begin(); position != m_Instances.end();)
			{
				auto& instance = *position->second;
				if (!m_Scene.IsAlive(instance.Handle) || !m_Scene.HasComponent<ScriptComponent>(instance.Handle) ||
					m_Scene.GetComponent<ScriptComponent>(instance.Handle).Asset != instance.Asset)
				{
					if (instance.Created)
					{
						instance.Created = false;
						Call(instance, "OnDestroy");
					}
					position = m_Instances.erase(position);
				}
				else
					++position;
			}
		}
		void Step()
		{
			if (m_Faulted || m_Stopped || m_Advancing)
				throw std::logic_error("Script world is faulted or stopped");
			m_Advancing = true;
			try
			{
				auto snapshot = m_Scene.GetEntities();
				ValidateSceneScripts(m_Scene);
				Cleanup();
				for (auto entity : snapshot)
				{
					if (!m_Scene.HasComponent<ScriptComponent>(entity))
						continue;
					auto id = m_Scene.GetUUID(entity);
					if (!m_Instances.contains(id))
					{
						auto loaded = Load(entity, m_Scene.GetComponent<ScriptComponent>(entity).Asset);
						m_Instances.emplace(id, std::move(loaded));
					}
					auto& instance = *m_Instances.at(id);
					if (!instance.Created)
					{
						instance.Created = true;
						Call(instance, "OnCreate");
					}
					if (m_Scene.IsAlive(entity) && m_Scene.HasComponent<ScriptComponent>(entity) &&
						m_Scene.GetComponent<ScriptComponent>(entity).Asset == instance.Asset)
						Call(instance, "OnUpdate");
				}
				Cleanup();
				m_Advancing = false;
			}
			catch (...)
			{
				m_Advancing = false;
				m_Faulted = true;
				throw;
			}
		}
		void Stop()
		{
			if (m_Advancing)
				throw std::logic_error("Cannot stop scripts during a step");
			if (m_Stopped)
				return;
			m_Stopped = true;
			std::exception_ptr failure;
			for (auto& [id, instance] : m_Instances)
			{
				(void)id;
				if (!instance->Created)
					continue;
				instance->Created = false;
				try
				{
					Call(*instance, "OnDestroy");
				}
				catch (...)
				{
					if (!failure)
						failure = std::current_exception();
				}
			}
			m_Instances.clear();
			if (failure)
				std::rethrow_exception(failure);
		}
		static constexpr size_t SceneSerializerLimit = 100000;
		static constexpr double FixedStepClockDelta = 1.0 / 60.0;
		Scene& m_Scene;
		SourceProvider m_Source;
		PhysicsWorld* m_Physics;
		size_t m_Memory = 0;
		std::map<UUID, std::unique_ptr<Instance>> m_Instances;
		bool m_InCallback = false, m_Faulted = false, m_Stopped = false, m_Advancing = false;
	};
	ScriptWorld::ScriptWorld(Scene& scene, SourceProvider source, PhysicsWorld* physics)
		: m_Impl(std::make_unique<Impl>(scene, std::move(source), physics))
	{
	}
	ScriptWorld::~ScriptWorld() = default;
	void ScriptWorld::Step()
	{
		m_Impl->Step();
	}
	void ScriptWorld::Stop()
	{
		m_Impl->Stop();
	}
	size_t ScriptWorld::GetInstanceCount() const
	{
		return m_Impl->m_Instances.size();
	}
}
