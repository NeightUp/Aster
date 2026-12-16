#include "Aster/Scripting/ScriptWorld.h"
#include "Aster/Audio/AudioWorld.h"
#include "Aster/Input/InputState.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scripting/GameStorage.h"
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
#include <type_traits>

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
		enum class Command
		{
			ReadSave,
			WriteSave,
			CreateEntity,
			FindEntity,
			GetEntities,
			IsAlive,
			Destroy,
			GetUUID,
			GetName,
			SetName,
			GetPosition,
			SetPosition,
			GetScale,
			SetScale,
			GetRotation,
			SetRotation,
			GetVelocity,
			SetVelocity,
			AddImpulse,
			GetAngularVelocity,
			SetAngularVelocity,
			AddAngularImpulse,
			MoveKinematic,
			Equal,
			SpawnPrefab,
			PlayAudio,
			StopAudio,
			PauseAudio,
			ResumeAudio,
			IsAudioPlaying,
			RayCast,
			OverlapSphere,
			OverlapBody,
			KeyDown,
			KeyPressed,
			KeyReleased,
			MouseDown,
			MousePressed,
			MouseReleased,
			Cursor,
			CursorRay,
			MousePressRay,
			ViewportSize,
			Scroll,
			Focused,
			GetCamera,
			SetCamera,
			RemoveCamera,
			GetMeshRenderer,
			SetMeshRenderer,
			RemoveMeshRenderer,
			GetEnvironment,
			SetEnvironment,
			RemoveEnvironment,
			GetDirectionalLight,
			SetDirectionalLight,
			RemoveDirectionalLight,
			GetRenderSettings,
			SetRenderSettings,
			RemoveRenderSettings,
			GetScript,
			SetScript,
			RemoveScript,
			GetAudioSource,
			SetAudioSource,
			RemoveAudioSource,
			GetRigidBody,
			SetRigidBody,
			GetCollider,
			SetBoxBody,
			SetSphereBody,
			SetCapsuleBody,
			RemovePhysicsBody,
		};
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
		Impl(Scene& scene, SourceProvider source, PhysicsWorld* physics, PrefabProvider prefab, AudioWorld* audio,
			 const InputState* input, const GameStorage* storage)
			: m_Scene(scene), m_Source(std::move(source)), m_Physics(physics), m_Prefab(std::move(prefab)),
			  m_Audio(audio), m_Input(input), m_Storage(storage)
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
		static bool Boolean(lua_State* state, int index)
		{
			if (lua_type(state, index) != LUA_TBOOLEAN)
				throw std::invalid_argument("Expected a boolean");
			return lua_toboolean(state, index) != 0;
		}
		template <typename Component, bool Get, bool Set>
		static int ComponentAccess(lua_State* state, Scene& scene, Entity entity)
		{
			if constexpr (Get)
			{
				if (!scene.HasComponent<Component>(entity))
				{
					lua_pushnil(state);
					return 1;
				}
				// Copy before allocating Lua strings: GC may invoke gameplay finalizers.
				const auto value = scene.GetComponent<Component>(entity);
				if constexpr (std::is_same_v<Component, ScriptComponent> ||
							  std::is_same_v<Component, AudioSourceComponent>)
				{
					lua_pushlstring(state, value.Asset.data(), value.Asset.size());
					if constexpr (std::is_same_v<Component, ScriptComponent>)
						return 1;
					else
					{
						lua_pushnumber(state, value.Volume);
						lua_pushboolean(state, value.Loop);
						lua_pushboolean(state, value.Spatial);
						lua_pushboolean(state, value.AutoPlay);
						return 5;
					}
				}
				else if constexpr (std::is_same_v<Component, CameraComponent>)
					return PushVector(state, {value.VerticalFovRadians, value.NearClip, value.FarClip});
				else if constexpr (std::is_same_v<Component, DirectionalLightComponent>)
				{
					PushVector(state, value.Color);
					lua_pushnumber(state, value.Intensity);
					return 4;
				}
				else if constexpr (std::is_same_v<Component, RenderSettingsComponent>)
				{
					lua_pushnumber(state, value.ExposureEV);
					lua_pushboolean(state, value.ShadowsEnabled);
					lua_pushboolean(state, value.AmbientOcclusionEnabled);
					PushVector(state, {value.AmbientRadius, value.AmbientBias, value.AmbientStrength});
					return 6;
				}
				else
				{
					lua_pushlstring(state, value.AssetPath.data(), value.AssetPath.size());
					if constexpr (std::is_same_v<Component, MeshRendererComponent>)
					{
						lua_pushinteger(state, value.MeshIndex);
						return 2;
					}
					else
					{
						lua_pushnumber(state, value.Intensity);
						lua_pushnumber(state, value.RotationRadians);
						return 3;
					}
				}
			}
			else
			{
				Current(state).Owner.RequireMutation();
				if constexpr (!Set)
				{
					lua_pushboolean(state, scene.RemoveComponent<Component>(entity));
					return 1;
				}
				else
				{
					Component value;
					if constexpr (std::is_same_v<Component, ScriptComponent>)
						value = {String(state, 2)};
					else if constexpr (std::is_same_v<Component, AudioSourceComponent>)
						value = {String(state, 2), Number(state, 3), Boolean(state, 4), Boolean(state, 5),
								 Boolean(state, 6)};
					else if constexpr (std::is_same_v<Component, CameraComponent>)
					{
						value = {Number(state, 2), Number(state, 3), Number(state, 4)};
						(void)value.GetProjection(1);
					}
					else if constexpr (std::is_same_v<Component, DirectionalLightComponent>)
						value = {Vector(state, 2), Number(state, 5)};
					else if constexpr (std::is_same_v<Component, RenderSettingsComponent>)
						value = {Number(state, 2), Boolean(state, 3), Boolean(state, 4),
								 Number(state, 5), Number(state, 6),  Number(state, 7)};
					else if constexpr (std::is_same_v<Component, MeshRendererComponent>)
					{
						if (!lua_isinteger(state, 3) || lua_tointeger(state, 3) < 0 ||
							lua_tointeger(state, 3) > std::numeric_limits<uint32_t>::max())
							throw std::invalid_argument("Mesh index must be an unsigned 32-bit integer");
						value = {String(state, 2), static_cast<uint32_t>(lua_tointeger(state, 3))};
					}
					else
						value = {String(state, 2), Number(state, 3), Number(state, 4)};
					if constexpr (!std::is_same_v<Component, CameraComponent>)
						value.Validate();
					const bool existed = scene.HasComponent<Component>(entity);
					Component previous = existed ? scene.GetComponent<Component>(entity) : Component{};
					static_assert(std::is_nothrow_move_assignable_v<Component>);
					if (existed)
						scene.GetComponent<Component>(entity) = std::move(value);
					else
						scene.AddComponent<Component>(entity, std::move(value));
					try
					{
						if constexpr (std::is_same_v<Component, ScriptComponent>)
							ValidateSceneScripts(scene);
						else if constexpr (std::is_same_v<Component, AudioSourceComponent>)
							(void)PrepareAudioSources(scene);
						else if constexpr (std::is_same_v<Component, DirectionalLightComponent>)
							(void)PrepareDirectionalLights(scene);
						else if constexpr (std::is_same_v<Component, RenderSettingsComponent>)
							(void)PrepareRenderSettings(scene);
						else if constexpr (std::is_same_v<Component, EnvironmentComponent>)
						{
							size_t count = 0;
							for (auto handle : scene.GetEntities())
								if (scene.HasComponent<Component>(handle) && ++count > 1)
									throw std::invalid_argument("Scene may contain only one environment");
						}
					}
					catch (...)
					{
						if (existed)
							scene.GetComponent<Component>(entity) = std::move(previous);
						else
							scene.RemoveComponent<Component>(entity);
						throw;
					}
					return 0;
				}
			}
		}
		template <Command Operation>
		static int PhysicsComponentAccess(lua_State* state, Scene& scene, Entity entity)
		{
			if constexpr (Operation == Command::GetRigidBody)
			{
				if (!scene.HasComponent<RigidBodyComponent>(entity))
				{
					lua_pushnil(state);
					return 1;
				}
				const auto body = scene.GetComponent<RigidBodyComponent>(entity);
				lua_pushstring(state, body.Motion == BodyMotion::Static		 ? "static"
									  : body.Motion == BodyMotion::Kinematic ? "kinematic"
																			 : "dynamic");
				lua_pushnumber(state, body.Mass);
				lua_pushnumber(state, body.Friction);
				lua_pushnumber(state, body.Restitution);
				lua_pushnumber(state, body.GravityScale);
				lua_pushboolean(state, body.Sensor);
				lua_pushboolean(state, body.Continuous);
				PushVector(state, body.InitialLinearVelocity);
				return 10;
			}
			else if constexpr (Operation == Command::GetCollider)
			{
				if (!scene.HasComponent<ColliderComponent>(entity))
				{
					lua_pushnil(state);
					return 1;
				}
				const auto collider = scene.GetComponent<ColliderComponent>(entity);
				if (collider.Shape == ColliderShape::Box)
				{
					lua_pushliteral(state, "box");
					PushVector(state, collider.HalfExtents);
					return 4;
				}
				lua_pushstring(state, collider.Shape == ColliderShape::Sphere ? "sphere" : "capsule");
				lua_pushnumber(state, collider.Radius);
				if (collider.Shape == ColliderShape::Sphere)
					return 2;
				lua_pushnumber(state, collider.HalfHeight);
				return 3;
			}
			else
			{
				Current(state).Owner.RequireMutation();
				if constexpr (Operation == Command::RemovePhysicsBody)
				{
					lua_pushboolean(state, Aster::RemovePhysicsBody(scene, entity));
					return 1;
				}
				else
				{
					auto body = scene.HasComponent<RigidBodyComponent>(entity)
									? scene.GetComponent<RigidBodyComponent>(entity)
									: RigidBodyComponent{};
					ColliderComponent collider;
					if constexpr (Operation == Command::SetRigidBody)
					{
						collider = scene.GetComponent<ColliderComponent>(entity);
						const auto motion = String(state, 2);
						if (motion != "static" && motion != "kinematic" && motion != "dynamic")
							throw std::invalid_argument("Expected static, kinematic or dynamic body motion");
						body = {motion == "static"		? BodyMotion::Static
								: motion == "kinematic" ? BodyMotion::Kinematic
														: BodyMotion::Dynamic,
								Number(state, 3),
								Number(state, 4),
								Number(state, 5),
								Number(state, 6),
								Boolean(state, 7),
								Boolean(state, 8),
								Vector(state, 9)};
					}
					else if constexpr (Operation == Command::SetBoxBody)
						collider.HalfExtents = Vector(state, 2);
					else
					{
						collider.Shape =
							Operation == Command::SetSphereBody ? ColliderShape::Sphere : ColliderShape::Capsule;
						collider.Radius = Number(state, 2);
						if constexpr (Operation == Command::SetCapsuleBody)
							collider.HalfHeight = Number(state, 3);
					}
					SetPhysicsBody(scene, entity, body, collider);
					return 0;
				}
			}
		}
		template <Command Operation>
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
		template <Command Operation>
		static int Execute(lua_State* state)
		{
			auto& instance = Current(state);
			auto& owner = instance.Owner;
			auto& scene = owner.m_Scene;
			if constexpr (Operation == Command::ReadSave || Operation == Command::WriteSave)
			{
				owner.RequireMutation();
				if (!owner.m_Storage)
				{
					lua_pushnil(state);
					lua_pushliteral(state, "disabled");
					return 2;
				}
				std::optional<std::string> data;
				try
				{
					const auto key = String(state, 1, 32);
					if constexpr (Operation == Command::WriteSave)
						owner.m_Storage->Write(key, String(state, 2, GameStorage::MaxBytes));
					else
						data = owner.m_Storage->Read(key);
				}
				catch (const std::exception&)
				{
					lua_pushnil(state);
					lua_pushliteral(state, "storage error");
					return 2;
				}
				if constexpr (Operation == Command::WriteSave)
					lua_pushboolean(state, 1);
				else if (data)
					lua_pushlstring(state, data->data(), data->size());
				else
				{
					lua_pushnil(state);
					lua_pushliteral(state, "missing");
					return 2;
				}
				return 1;
			}
			else if constexpr (Operation == Command::OverlapSphere || Operation == Command::OverlapBody)
			{
				if (!owner.m_Physics)
					throw std::invalid_argument("Physics world is unavailable");
				owner.RequireMutation();
				const auto entities = [&]
				{
					if constexpr (Operation == Command::OverlapSphere)
						return owner.m_Physics->OverlapSphere(Vector(state, 1), Number(state, 4));
					else
						return owner.m_Physics->OverlapBody(Handle(state, 1));
				}();
				lua_createtable(state, static_cast<int>(entities.size()), 0);
				lua_Integer index = 1;
				for (auto entity : entities)
				{
					PushEntity(state, entity);
					lua_rawseti(state, -2, index++);
				}
				return 1;
			}
			else if constexpr (Operation == Command::RayCast)
			{
				if (!owner.m_Physics)
					throw std::invalid_argument("Physics world is unavailable");
				owner.RequireMutation();
				auto hit = owner.m_Physics->RayCast(Vector(state, 1), Vector(state, 4));
				if (!hit)
				{
					lua_pushnil(state);
					return 1;
				}
				PushEntity(state, hit->Handle);
				lua_pushnumber(state, hit->Fraction);
				PushVector(state, hit->Position);
				PushVector(state, hit->Normal);
				return 8;
			}
			else if constexpr (Operation >= Command::KeyDown && Operation <= Command::Focused)
			{
				if (!owner.m_Input)
					throw std::invalid_argument("Input state is unavailable");
				const auto& input = *owner.m_Input;
				if constexpr (Operation <= Command::KeyReleased)
				{
					auto key = ParseKey(String(state, 1, 32));
					if constexpr (Operation == Command::KeyDown)
						lua_pushboolean(state, input.IsKeyDown(key));
					else if constexpr (Operation == Command::KeyPressed)
						lua_pushboolean(state, input.WasKeyPressed(key));
					else
						lua_pushboolean(state, input.WasKeyReleased(key));
					return 1;
				}
				else if constexpr (Operation <= Command::MouseReleased)
				{
					auto button = ParseMouseButton(String(state, 1, 32));
					if constexpr (Operation == Command::MouseDown)
						lua_pushboolean(state, input.IsMouseDown(button));
					else if constexpr (Operation == Command::MousePressed)
						lua_pushboolean(state, input.WasMousePressed(button));
					else
						lua_pushboolean(state, input.WasMouseReleased(button));
					return 1;
				}
				else if constexpr (Operation == Command::CursorRay || Operation == Command::MousePressRay)
				{
					const auto ray = [&]
					{
						if constexpr (Operation == Command::MousePressRay)
							return input.GetMousePressRay(ParseMouseButton(String(state, 1, 32)));
						else
							return input.GetCursorRay();
					}();
					if (!ray)
					{
						lua_pushnil(state);
						return 1;
					}
					for (int i = 0; i < 3; ++i)
						lua_pushnumber(state, ray->Origin[i]);
					for (int i = 0; i < 3; ++i)
						lua_pushnumber(state, ray->Direction[i]);
					return 6;
				}
				else if constexpr (Operation == Command::ViewportSize)
				{
					const auto size = input.GetViewportSize();
					if (!size)
					{
						lua_pushnil(state);
						return 1;
					}
					lua_pushnumber(state, size->x);
					lua_pushnumber(state, size->y);
					return 2;
				}
				else if constexpr (Operation == Command::Focused)
				{
					lua_pushboolean(state, input.IsFocused());
					return 1;
				}
				else
				{
					auto value = Operation == Command::Cursor ? input.GetCursorPosition() : input.GetScroll();
					lua_pushnumber(state, value.x);
					lua_pushnumber(state, value.y);
					return 2;
				}
			}
			else if constexpr (Operation == Command::SpawnPrefab)
			{
				owner.RequireMutation();
				if (!owner.m_Prefab)
					throw std::invalid_argument("Prefab provider is unavailable");
				auto asset = String(state, 1);
				ValidateAssetPath(asset);
				auto offset = lua_gettop(state) == 1 ? glm::vec3(0) : Vector(state, 2);
				auto prefab = owner.m_Prefab(asset);
				if (!prefab)
					throw std::invalid_argument("Prefab provider returned no scene");
				if (prefab->GetEntityCount() > MaxPrefabEntities)
					throw std::invalid_argument("Prefab exceeds 1024 entities");
				lua_createtable(state, static_cast<int>(prefab->GetEntityCount()), 0);
				for (size_t index = 0; index < prefab->GetEntityCount(); ++index)
				{
					PushEntity(state, {});
					lua_rawseti(state, -2, static_cast<lua_Integer>(index + 1));
				}
				auto entities = InstantiatePrefab(scene, *prefab, offset);
				for (size_t index = 0; index < entities.size(); ++index)
				{
					lua_rawgeti(state, -1, static_cast<lua_Integer>(index + 1));
					static_cast<UserEntity*>(lua_touserdata(state, -1))->Handle = entities[index];
					lua_pop(state, 1);
				}
				return 1;
			}
			else if constexpr (Operation == Command::Equal)
			{
				lua_pushboolean(state, Handle(state, 1) == Handle(state, 2));
				return 1;
			}
			else if constexpr (Operation == Command::CreateEntity) // Aster.CreateEntity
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
			else if constexpr (Operation == Command::FindEntity) // FindEntity
			{
				auto entity = scene.FindEntity(UUID::Parse(String(state, 1)));
				if (scene.IsAlive(entity))
					PushEntity(state, entity);
				else
					lua_pushnil(state);
				return 1;
			}
			else if constexpr (Operation == Command::GetEntities) // GetEntities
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
			else if constexpr (Operation == Command::IsAlive)
			{
				lua_pushboolean(state, scene.IsAlive(Handle(state, 1)));
				return 1;
			}
			else
			{
				auto entity = Handle(state, 1);
				if (!scene.IsAlive(entity))
					throw std::invalid_argument("Script entity is stale or foreign");
				if constexpr (Operation == Command::Destroy)
				{
					owner.RequireMutation();
					scene.DestroyEntity(entity);
					return 0;
				}
				else if constexpr (Operation == Command::GetUUID)
				{
					auto id = scene.GetUUID(entity).ToString();
					lua_pushlstring(state, id.data(), id.size());
					return 1;
				}
				else if constexpr (Operation == Command::GetName)
				{
					const auto name = scene.GetComponent<TagComponent>(entity).Tag;
					lua_pushlstring(state, name.data(), name.size());
					return 1;
				}
				else if constexpr (Operation == Command::SetName)
				{
					owner.RequireMutation();
					auto name = String(state, 2);
					if (scene.HasComponent<TagComponent>(entity))
						scene.GetComponent<TagComponent>(entity).Tag = std::move(name);
					else
						scene.AddComponent<TagComponent>(entity, std::move(name));
					return 0;
				}
				else if constexpr (Operation >= Command::GetCamera && Operation <= Command::RemoveCamera)
					return ComponentAccess<CameraComponent, Operation == Command::GetCamera,
										   Operation == Command::SetCamera>(state, scene, entity);
				else if constexpr (Operation >= Command::GetMeshRenderer && Operation <= Command::RemoveMeshRenderer)
					return ComponentAccess<MeshRendererComponent, Operation == Command::GetMeshRenderer,
										   Operation == Command::SetMeshRenderer>(state, scene, entity);
				else if constexpr (Operation >= Command::GetEnvironment && Operation <= Command::RemoveEnvironment)
					return ComponentAccess<EnvironmentComponent, Operation == Command::GetEnvironment,
										   Operation == Command::SetEnvironment>(state, scene, entity);
				else if constexpr (Operation >= Command::GetDirectionalLight &&
								   Operation <= Command::RemoveDirectionalLight)
					return ComponentAccess<DirectionalLightComponent, Operation == Command::GetDirectionalLight,
										   Operation == Command::SetDirectionalLight>(state, scene, entity);
				else if constexpr (Operation >= Command::GetRenderSettings &&
								   Operation <= Command::RemoveRenderSettings)
					return ComponentAccess<RenderSettingsComponent, Operation == Command::GetRenderSettings,
										   Operation == Command::SetRenderSettings>(state, scene, entity);
				else if constexpr (Operation >= Command::GetScript && Operation <= Command::RemoveScript)
					return ComponentAccess<ScriptComponent, Operation == Command::GetScript,
										   Operation == Command::SetScript>(state, scene, entity);
				else if constexpr (Operation >= Command::GetAudioSource && Operation <= Command::RemoveAudioSource)
					return ComponentAccess<AudioSourceComponent, Operation == Command::GetAudioSource,
										   Operation == Command::SetAudioSource>(state, scene, entity);
				else if constexpr (Operation >= Command::GetRigidBody && Operation <= Command::RemovePhysicsBody)
					return PhysicsComponentAccess<Operation>(state, scene, entity);
				else if constexpr (Operation >= Command::PlayAudio && Operation <= Command::IsAudioPlaying)
				{
					if (!owner.m_Audio)
						throw std::invalid_argument("Audio world is unavailable");
					owner.RequireMutation();
					if constexpr (Operation == Command::IsAudioPlaying)
					{
						lua_pushboolean(state, owner.m_Audio->IsPlaying(entity));
						return 1;
					}
					else
					{
						if constexpr (Operation == Command::PlayAudio)
							owner.m_Audio->Play(entity);
						else if constexpr (Operation == Command::StopAudio)
							owner.m_Audio->Stop(entity);
						else if constexpr (Operation == Command::PauseAudio)
							owner.m_Audio->Pause(entity);
						else
							owner.m_Audio->Resume(entity);
						return 0;
					}
				}
				else if constexpr (Operation >= Command::GetPosition && Operation <= Command::SetRotation)
				{
					TransformComponent transform = scene.HasComponent<TransformComponent>(entity)
													   ? scene.GetComponent<TransformComponent>(entity)
													   : TransformComponent{};
					if constexpr (Operation == Command::GetPosition)
						return PushVector(state, transform.Position);
					else if constexpr (Operation == Command::GetScale)
						return PushVector(state, transform.Scale);
					else if constexpr (Operation == Command::GetRotation)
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
						if constexpr (Operation == Command::SetPosition)
							transform.Position = Vector(state, 2);
						else if constexpr (Operation == Command::SetScale)
							transform.Scale = Vector(state, 2);
						else
							transform.Rotation = {Number(state, 2), Number(state, 3), Number(state, 4),
												  Number(state, 5)};
						(void)transform.GetMatrix();
						bool hadTransform = scene.HasComponent<TransformComponent>(entity);
						auto previous =
							hadTransform ? scene.GetComponent<TransformComponent>(entity) : TransformComponent{};
						if (hadTransform)
							scene.GetComponent<TransformComponent>(entity) = transform;
						else
							scene.AddComponent<TransformComponent>(entity, transform);
						try
						{
							(void)PreparePhysicsBodies(scene);
							(void)PrepareAudioSources(scene);
						}
						catch (...)
						{
							if (hadTransform)
								scene.GetComponent<TransformComponent>(entity) = previous;
							else
								scene.RemoveComponent<TransformComponent>(entity);
							throw;
						}
						return 0;
					}
				}
				else
				{
					if (!owner.m_Physics)
						throw std::invalid_argument("Physics world is unavailable");
					owner.RequireMutation();
					owner.m_Physics->Synchronize();
					if constexpr (Operation == Command::GetVelocity)
						return PushVector(state, owner.m_Physics->GetLinearVelocity(entity));
					else if constexpr (Operation == Command::GetAngularVelocity)
						return PushVector(state, owner.m_Physics->GetAngularVelocity(entity));
					else
					{
						if constexpr (Operation == Command::SetVelocity)
							owner.m_Physics->SetLinearVelocity(entity, Vector(state, 2));
						else if constexpr (Operation == Command::AddImpulse)
							owner.m_Physics->AddImpulse(entity, Vector(state, 2));
						else if constexpr (Operation == Command::SetAngularVelocity)
							owner.m_Physics->SetAngularVelocity(entity, Vector(state, 2));
						else if constexpr (Operation == Command::AddAngularImpulse)
							owner.m_Physics->AddAngularImpulse(entity, Vector(state, 2));
						else
							owner.m_Physics->MoveKinematic(
								entity, Vector(state, 2),
								{Number(state, 5), Number(state, 6), Number(state, 7), Number(state, 8)});
						return 0;
					}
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
			const luaL_Reg methods[]{{"__eq", Dispatch<Command::Equal>},
									 {"GetRigidBody", Dispatch<Command::GetRigidBody>},
									 {"SetRigidBody", Dispatch<Command::SetRigidBody>},
									 {"GetCollider", Dispatch<Command::GetCollider>},
									 {"SetBoxBody", Dispatch<Command::SetBoxBody>},
									 {"SetSphereBody", Dispatch<Command::SetSphereBody>},
									 {"SetCapsuleBody", Dispatch<Command::SetCapsuleBody>},
									 {"RemovePhysicsBody", Dispatch<Command::RemovePhysicsBody>},
									 {"GetScript", Dispatch<Command::GetScript>},
									 {"SetScript", Dispatch<Command::SetScript>},
									 {"RemoveScript", Dispatch<Command::RemoveScript>},
									 {"GetAudioSource", Dispatch<Command::GetAudioSource>},
									 {"SetAudioSource", Dispatch<Command::SetAudioSource>},
									 {"RemoveAudioSource", Dispatch<Command::RemoveAudioSource>},
									 {"GetCamera", Dispatch<Command::GetCamera>},
									 {"SetCamera", Dispatch<Command::SetCamera>},
									 {"RemoveCamera", Dispatch<Command::RemoveCamera>},
									 {"GetMeshRenderer", Dispatch<Command::GetMeshRenderer>},
									 {"SetMeshRenderer", Dispatch<Command::SetMeshRenderer>},
									 {"RemoveMeshRenderer", Dispatch<Command::RemoveMeshRenderer>},
									 {"GetEnvironment", Dispatch<Command::GetEnvironment>},
									 {"SetEnvironment", Dispatch<Command::SetEnvironment>},
									 {"RemoveEnvironment", Dispatch<Command::RemoveEnvironment>},
									 {"GetDirectionalLight", Dispatch<Command::GetDirectionalLight>},
									 {"SetDirectionalLight", Dispatch<Command::SetDirectionalLight>},
									 {"RemoveDirectionalLight", Dispatch<Command::RemoveDirectionalLight>},
									 {"GetRenderSettings", Dispatch<Command::GetRenderSettings>},
									 {"SetRenderSettings", Dispatch<Command::SetRenderSettings>},
									 {"RemoveRenderSettings", Dispatch<Command::RemoveRenderSettings>},
									 {"PlayAudio", Dispatch<Command::PlayAudio>},
									 {"StopAudio", Dispatch<Command::StopAudio>},
									 {"PauseAudio", Dispatch<Command::PauseAudio>},
									 {"ResumeAudio", Dispatch<Command::ResumeAudio>},
									 {"IsAudioPlaying", Dispatch<Command::IsAudioPlaying>},
									 {"IsAlive", Dispatch<Command::IsAlive>},
									 {"Destroy", Dispatch<Command::Destroy>},
									 {"GetUUID", Dispatch<Command::GetUUID>},
									 {"GetName", Dispatch<Command::GetName>},
									 {"SetName", Dispatch<Command::SetName>},
									 {"GetPosition", Dispatch<Command::GetPosition>},
									 {"SetPosition", Dispatch<Command::SetPosition>},
									 {"GetScale", Dispatch<Command::GetScale>},
									 {"SetScale", Dispatch<Command::SetScale>},
									 {"GetRotation", Dispatch<Command::GetRotation>},
									 {"SetRotation", Dispatch<Command::SetRotation>},
									 {"GetLinearVelocity", Dispatch<Command::GetVelocity>},
									 {"SetLinearVelocity", Dispatch<Command::SetVelocity>},
									 {"AddImpulse", Dispatch<Command::AddImpulse>},
									 {"GetAngularVelocity", Dispatch<Command::GetAngularVelocity>},
									 {"SetAngularVelocity", Dispatch<Command::SetAngularVelocity>},
									 {"AddAngularImpulse", Dispatch<Command::AddAngularImpulse>},
									 {"OverlapBody", Dispatch<Command::OverlapBody>},
									 {"MoveKinematic", Dispatch<Command::MoveKinematic>},
									 {nullptr, nullptr}};
			luaL_setfuncs(state, methods, 0);
			lua_pop(state, 1);
			lua_newtable(state);
			const luaL_Reg engine[]{{"ReadSave", Dispatch<Command::ReadSave>},
									{"WriteSave", Dispatch<Command::WriteSave>},
									{"SpawnPrefab", Dispatch<Command::SpawnPrefab>},
									{"CreateEntity", Dispatch<Command::CreateEntity>},
									{"FindEntity", Dispatch<Command::FindEntity>},
									{"GetEntities", Dispatch<Command::GetEntities>},
									{"RayCast", Dispatch<Command::RayCast>},
									{"OverlapSphere", Dispatch<Command::OverlapSphere>},
									{nullptr, nullptr}};
			luaL_setfuncs(state, engine, 0);
			lua_newtable(state);
			const luaL_Reg input[]{{"IsKeyDown", Dispatch<Command::KeyDown>},
								   {"WasKeyPressed", Dispatch<Command::KeyPressed>},
								   {"WasKeyReleased", Dispatch<Command::KeyReleased>},
								   {"IsMouseDown", Dispatch<Command::MouseDown>},
								   {"WasMousePressed", Dispatch<Command::MousePressed>},
								   {"WasMouseReleased", Dispatch<Command::MouseReleased>},
								   {"GetCursorPosition", Dispatch<Command::Cursor>},
								   {"GetCursorRay", Dispatch<Command::CursorRay>},
								   {"GetMousePressRay", Dispatch<Command::MousePressRay>},
								   {"GetViewportSize", Dispatch<Command::ViewportSize>},
								   {"GetScroll", Dispatch<Command::Scroll>},
								   {"IsFocused", Dispatch<Command::Focused>},
								   {nullptr, nullptr}};
			luaL_setfuncs(state, input, 0);
			lua_setfield(state, -2, "Input");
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
		PrefabProvider m_Prefab;
		AudioWorld* m_Audio;
		const InputState* m_Input;
		const GameStorage* m_Storage;
		size_t m_Memory = 0;
		std::map<UUID, std::unique_ptr<Instance>> m_Instances;
		bool m_InCallback = false, m_Faulted = false, m_Stopped = false, m_Advancing = false;
	};
	ScriptWorld::ScriptWorld(Scene& scene, SourceProvider source, PhysicsWorld* physics, PrefabProvider prefab,
							 AudioWorld* audio, const InputState* input, const GameStorage* storage)
		: m_Impl(std::make_unique<Impl>(scene, std::move(source), physics, std::move(prefab), audio, input, storage))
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
