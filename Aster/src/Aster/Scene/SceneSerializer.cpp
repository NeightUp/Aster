#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Physics/PhysicsScene.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <initializer_list>
#include <limits>
#include <unordered_set>

namespace Aster
{

	namespace
	{
		using Json = nlohmann::json;

		void Fields(const Json& object, std::initializer_list<const char*> names)
		{
			if (!object.is_object() || object.size() != names.size())
				throw std::invalid_argument("Scene object has missing or unknown fields");
			for (const char* name : names)
				if (!object.contains(name))
					throw std::invalid_argument(std::string("Missing field: ") + name);
		}

		float Number(const Json& value)
		{
			if (!value.is_number())
				throw std::invalid_argument("Expected a numeric component value");
			double number = value.get<double>();
			if (!std::isfinite(number) || number > std::numeric_limits<float>::max() ||
				number < std::numeric_limits<float>::lowest())
				throw std::invalid_argument("Component numbers must be finite float values");
			return static_cast<float>(number);
		}
		bool Boolean(const Json& value)
		{
			if (!value.is_boolean())
				throw std::invalid_argument("Expected a boolean component value");
			return value.get<bool>();
		}

		glm::vec3 Vector(const Json& value)
		{
			if (!value.is_array() || value.size() != 3)
				throw std::invalid_argument("Expected a three-element vector");
			return {Number(value[0]), Number(value[1]), Number(value[2])};
		}

		Json Vector(glm::vec3 value)
		{
			return Json::array({value.x, value.y, value.z});
		}
	}

	std::string SceneSerializer::Serialize(const Scene& scene)
	{
		if (scene.GetEntityCount() > MaxEntities)
			throw std::invalid_argument("Scene exceeds entity limit");
		Json entities = Json::array();
		(void)PrepareDirectionalLights(scene);
		(void)PrepareRenderSettings(scene);
		(void)PreparePhysicsBodies(scene);
		ValidateSceneScripts(scene);
		(void)PrepareAudioSources(scene);
		bool hasEnvironment = false;
		for (auto entity : scene.GetEntities())
		{
			for (auto type : scene.GetComponentTypes(entity))
				if (type != typeid(TagComponent) && type != typeid(TransformComponent) &&
					type != typeid(CameraComponent) && type != typeid(MeshRendererComponent) &&
					type != typeid(EnvironmentComponent) && type != typeid(DirectionalLightComponent) &&
					type != typeid(RenderSettingsComponent) && type != typeid(RigidBodyComponent) &&
					type != typeid(ColliderComponent) && type != typeid(ScriptComponent) &&
					type != typeid(AudioSourceComponent))
					throw std::invalid_argument("Scene contains a component without a serialization codec");
			Json components = Json::object();
			if (scene.HasComponent<AudioSourceComponent>(entity))
			{
				const auto& audio = scene.GetComponent<AudioSourceComponent>(entity);
				components["AudioSource"] = {{"asset", audio.Asset},
											 {"volume", audio.Volume},
											 {"loop", audio.Loop},
											 {"spatial", audio.Spatial},
											 {"autoPlay", audio.AutoPlay}};
			}
			if (scene.HasComponent<ScriptComponent>(entity))
			{
				const auto& script = scene.GetComponent<ScriptComponent>(entity);
				script.Validate();
				components["Script"] = {{"asset", script.Asset}};
			}
			if (scene.HasComponent<TagComponent>(entity))
				components["Tag"] = {{"name", scene.GetComponent<TagComponent>(entity).Tag}};
			if (scene.HasComponent<TransformComponent>(entity))
			{
				const auto& transform = scene.GetComponent<TransformComponent>(entity);
				transform.GetMatrix();
				components["Transform"] = {{"position", Vector(transform.Position)},
										   {"scale", Vector(transform.Scale)},
										   {"rotation", Json::array({transform.Rotation.w, transform.Rotation.x,
																	 transform.Rotation.y, transform.Rotation.z})}};
			}
			if (scene.HasComponent<CameraComponent>(entity))
			{
				const auto& camera = scene.GetComponent<CameraComponent>(entity);
				camera.GetProjection(1.0f);
				components["Camera"] = {
					{"verticalFov", camera.VerticalFovRadians}, {"near", camera.NearClip}, {"far", camera.FarClip}};
			}
			if (scene.HasComponent<MeshRendererComponent>(entity))
			{
				const auto& mesh = scene.GetComponent<MeshRendererComponent>(entity);
				mesh.Validate();
				components["MeshRenderer"] = {{"asset", mesh.AssetPath}, {"mesh", mesh.MeshIndex}};
			}
			if (scene.HasComponent<DirectionalLightComponent>(entity))
			{
				const auto& light = scene.GetComponent<DirectionalLightComponent>(entity);
				light.Validate();
				components["DirectionalLight"] = {{"color", Vector(light.Color)}, {"intensity", light.Intensity}};
			}
			if (scene.HasComponent<RenderSettingsComponent>(entity))
			{
				const auto& settings = scene.GetComponent<RenderSettingsComponent>(entity);
				components["RenderSettings"] = {{"exposure", settings.ExposureEV},
												{"shadows", settings.ShadowsEnabled},
												{"ambientOcclusion",
												 {{"enabled", settings.AmbientOcclusionEnabled},
												  {"radius", settings.AmbientRadius},
												  {"bias", settings.AmbientBias},
												  {"strength", settings.AmbientStrength}}}};
			}
			if (scene.HasComponent<RigidBodyComponent>(entity))
			{
				const auto& body = scene.GetComponent<RigidBodyComponent>(entity);
				const char* motion = body.Motion == BodyMotion::Static		? "static"
									 : body.Motion == BodyMotion::Kinematic ? "kinematic"
																			: "dynamic";
				components["RigidBody"] = {{"motion", motion},
										   {"mass", body.Mass},
										   {"friction", body.Friction},
										   {"restitution", body.Restitution},
										   {"gravityScale", body.GravityScale},
										   {"sensor", body.Sensor},
										   {"continuous", body.Continuous},
										   {"linearVelocity", Vector(body.InitialLinearVelocity)}};
				const auto& collider = scene.GetComponent<ColliderComponent>(entity);
				if (collider.Shape == ColliderShape::Box)
					components["Collider"] = {{"shape", "box"}, {"halfExtents", Vector(collider.HalfExtents)}};
				else if (collider.Shape == ColliderShape::Sphere)
					components["Collider"] = {{"shape", "sphere"}, {"radius", collider.Radius}};
				else
					components["Collider"] = {
						{"shape", "capsule"}, {"radius", collider.Radius}, {"halfHeight", collider.HalfHeight}};
			}
			if (scene.HasComponent<EnvironmentComponent>(entity))
			{
				if (hasEnvironment)
					throw std::invalid_argument("Scene may contain only one environment");
				hasEnvironment = true;
				const auto& environment = scene.GetComponent<EnvironmentComponent>(entity);
				environment.Validate();
				components["Environment"] = {{"asset", environment.AssetPath},
											 {"intensity", environment.Intensity},
											 {"rotation", environment.RotationRadians}};
			}
			entities.push_back({{"id", scene.GetUUID(entity).ToString()}, {"components", std::move(components)}});
		}
		Json root = {{"format", "aster.scene"}, {"version", 1}, {"entities", std::move(entities)}};
		auto result = root.dump(2) + "\n";
		if (result.size() > MaxDocumentBytes)
			throw std::invalid_argument("Scene document exceeds size limit");
		return result;
	}

	std::unique_ptr<Scene> SceneSerializer::Deserialize(std::string_view document)
	{
		if (document.size() > MaxDocumentBytes)
			throw std::invalid_argument("Scene document exceeds size limit");
		try
		{
			std::vector<std::unordered_set<std::string>> keys;
			auto callback = [&keys](int depth, Json::parse_event_t event, Json& value)
			{
				if (depth > 64)
					throw std::invalid_argument("Scene document exceeds nesting limit");
				if (event == Json::parse_event_t::object_start)
					keys.emplace_back();
				else if (event == Json::parse_event_t::object_end)
					keys.pop_back();
				else if (event == Json::parse_event_t::key && !keys.back().insert(value.get<std::string>()).second)
					throw std::invalid_argument("Scene document contains duplicate object keys");
				return true;
			};
			auto root = Json::parse(document.begin(), document.end(), callback);
			Fields(root, {"format", "version", "entities"});
			if (root.at("format") != "aster.scene" || !root.at("version").is_number_integer() ||
				root.at("version") != 1)
				throw std::invalid_argument("Unsupported scene format or version");
			const auto& entities = root.at("entities");
			if (!entities.is_array() || entities.size() > MaxEntities)
				throw std::invalid_argument("Invalid entity array or count");
			auto scene = std::make_unique<Scene>();
			bool hasEnvironment = false;
			for (const auto& record : entities)
			{
				Fields(record, {"id", "components"});
				auto id = UUID::Parse(record.at("id").get<std::string>());
				const auto& components = record.at("components");
				if (!components.is_object())
					throw std::invalid_argument("Entity components must be an object");
				auto entity = scene->CreateEntityWithUUID(id);
				if (!components.contains("Tag"))
					scene->RemoveComponent<TagComponent>(entity);
				for (auto position = components.begin(); position != components.end(); ++position)
				{
					const auto& component = position.value();
					if (position.key() == "Tag")
					{
						Fields(component, {"name"});
						scene->GetComponent<TagComponent>(entity).Tag = component.at("name").get<std::string>();
					}
					else if (position.key() == "Transform")
					{
						Fields(component, {"position", "rotation", "scale"});
						TransformComponent transform;
						transform.Position = Vector(component.at("position"));
						transform.Scale = Vector(component.at("scale"));
						const auto& rotation = component.at("rotation");
						if (!rotation.is_array() || rotation.size() != 4)
							throw std::invalid_argument("Expected a four-element quaternion");
						transform.Rotation = glm::quat(Number(rotation[0]), Number(rotation[1]), Number(rotation[2]),
													   Number(rotation[3]));
						transform.GetMatrix();
						scene->AddComponent<TransformComponent>(entity, transform);
					}
					else if (position.key() == "Camera")
					{
						Fields(component, {"verticalFov", "near", "far"});
						CameraComponent camera{Number(component.at("verticalFov")), Number(component.at("near")),
											   Number(component.at("far"))};
						camera.GetProjection(1.0f);
						scene->AddComponent<CameraComponent>(entity, camera);
					}
					else if (position.key() == "MeshRenderer")
					{
						Fields(component, {"asset", "mesh"});
						const auto& meshIndex = component.at("mesh");
						if (!meshIndex.is_number_integer() || meshIndex < 0 ||
							meshIndex > std::numeric_limits<uint32_t>::max())
							throw std::invalid_argument("Mesh index must be a uint32 integer");
						MeshRendererComponent mesh{component.at("asset").get<std::string>(), meshIndex.get<uint32_t>()};
						mesh.Validate();
						scene->AddComponent<MeshRendererComponent>(entity, std::move(mesh));
					}
					else if (position.key() == "DirectionalLight")
					{
						Fields(component, {"color", "intensity"});
						DirectionalLightComponent light{Vector(component.at("color")),
														Number(component.at("intensity"))};
						light.Validate();
						scene->AddComponent<DirectionalLightComponent>(entity, light);
					}
					else if (position.key() == "RenderSettings")
					{
						Fields(component, {"exposure", "shadows", "ambientOcclusion"});
						const auto& ambient = component.at("ambientOcclusion");
						Fields(ambient, {"enabled", "radius", "bias", "strength"});
						RenderSettingsComponent settings{
							Number(component.at("exposure")), Boolean(component.at("shadows")),
							Boolean(ambient.at("enabled")),	  Number(ambient.at("radius")),
							Number(ambient.at("bias")),		  Number(ambient.at("strength"))};
						settings.Validate();
						scene->AddComponent<RenderSettingsComponent>(entity, settings);
					}
					else if (position.key() == "AudioSource")
					{
						Fields(component, {"asset", "volume", "loop", "spatial", "autoPlay"});
						AudioSourceComponent audio{component.at("asset").get<std::string>(),
												   Number(component.at("volume")), Boolean(component.at("loop")),
												   Boolean(component.at("spatial")), Boolean(component.at("autoPlay"))};
						audio.Validate();
						scene->AddComponent<AudioSourceComponent>(entity, std::move(audio));
					}
					else if (position.key() == "Script")
					{
						Fields(component, {"asset"});
						ScriptComponent script{component.at("asset").get<std::string>()};
						script.Validate();
						scene->AddComponent<ScriptComponent>(entity, std::move(script));
					}
					else if (position.key() == "RigidBody")
					{
						Fields(component, {"motion", "mass", "friction", "restitution", "gravityScale", "sensor",
										   "continuous", "linearVelocity"});
						RigidBodyComponent body;
						auto motion = component.at("motion").get<std::string>();
						if (motion == "static")
							body.Motion = BodyMotion::Static;
						else if (motion == "kinematic")
							body.Motion = BodyMotion::Kinematic;
						else if (motion == "dynamic")
							body.Motion = BodyMotion::Dynamic;
						else
							throw std::invalid_argument("Unknown rigid body motion");
						body.Mass = Number(component.at("mass"));
						body.Friction = Number(component.at("friction"));
						body.Restitution = Number(component.at("restitution"));
						body.GravityScale = Number(component.at("gravityScale"));
						body.Sensor = Boolean(component.at("sensor"));
						body.Continuous = Boolean(component.at("continuous"));
						body.InitialLinearVelocity = Vector(component.at("linearVelocity"));
						body.Validate();
						scene->AddComponent<RigidBodyComponent>(entity, body);
					}
					else if (position.key() == "Collider")
					{
						ColliderComponent collider;
						auto shape = component.at("shape").get<std::string>();
						if (shape == "box")
						{
							Fields(component, {"shape", "halfExtents"});
							collider.Shape = ColliderShape::Box;
							collider.HalfExtents = Vector(component.at("halfExtents"));
						}
						else if (shape == "sphere")
						{
							Fields(component, {"shape", "radius"});
							collider.Shape = ColliderShape::Sphere;
							collider.Radius = Number(component.at("radius"));
						}
						else if (shape == "capsule")
						{
							Fields(component, {"shape", "radius", "halfHeight"});
							collider.Shape = ColliderShape::Capsule;
							collider.Radius = Number(component.at("radius"));
							collider.HalfHeight = Number(component.at("halfHeight"));
						}
						else
							throw std::invalid_argument("Unknown collider shape");
						collider.Validate();
						scene->AddComponent<ColliderComponent>(entity, collider);
					}
					else if (position.key() == "Environment")
					{
						Fields(component, {"asset", "intensity", "rotation"});
						if (hasEnvironment)
							throw std::invalid_argument("Scene may contain only one environment");
						hasEnvironment = true;
						EnvironmentComponent environment{component.at("asset").get<std::string>(),
														 Number(component.at("intensity")),
														 Number(component.at("rotation"))};
						environment.Validate();
						scene->AddComponent<EnvironmentComponent>(entity, std::move(environment));
					}
					else
						throw std::invalid_argument("Unknown scene component: " + position.key());
				}
			}
			(void)PrepareDirectionalLights(*scene);
			(void)PrepareRenderSettings(*scene);
			(void)PreparePhysicsBodies(*scene);
			ValidateSceneScripts(*scene);
			(void)PrepareAudioSources(*scene);
			return scene;
		}
		catch (const Json::exception& error)
		{
			throw std::invalid_argument(std::string("Invalid scene JSON: ") + error.what());
		}
	}

}
