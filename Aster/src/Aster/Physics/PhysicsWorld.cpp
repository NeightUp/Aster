#include "Aster/Physics/PhysicsWorld.h"

#include <Jolt/Jolt.h>

// Jolt.h must precede every other upstream Jolt header.
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>
#include <string>

namespace Aster
{
	namespace
	{
		std::mutex s_RegistrationMutex;
		size_t s_RegistrationUsers = 0;
		JPH::TraceFunction s_PreviousTrace = nullptr;
		void Trace(const char* format, ...)
		{
			va_list arguments;
			va_start(arguments, format);
			std::vfprintf(stderr, format, arguments);
			va_end(arguments);
			std::fputc('\n', stderr);
		}
#ifdef JPH_ENABLE_ASSERTS
		JPH::AssertFailedFunction s_PreviousAssert = nullptr;
		bool AssertFailed(const char* expression, const char* message, const char* file, JPH::uint line)
		{
			std::fprintf(stderr, "Jolt invariant failed: %s:%u %s %s\n", file, line, expression,
						 message ? message : "");
			std::abort();
		}
#endif
		class Registration
		{
		public:
			Registration()
			{
				std::lock_guard lock(s_RegistrationMutex);
				if (!s_RegistrationUsers)
				{
					if (JPH::Factory::sInstance)
						throw std::logic_error("Jolt is already registered outside Aster");
					JPH::RegisterDefaultAllocator();
					auto factory = std::make_unique<JPH::Factory>();
					s_PreviousTrace = JPH::Trace;
					JPH::Trace = Trace;
#ifdef JPH_ENABLE_ASSERTS
					s_PreviousAssert = JPH::AssertFailed;
					JPH::AssertFailed = AssertFailed;
#endif
					JPH::Factory::sInstance = factory.get();
					try
					{
						JPH::RegisterTypes();
					}
					catch (...)
					{
						JPH::UnregisterTypes();
						JPH::Factory::sInstance = nullptr;
						JPH::Trace = s_PreviousTrace;
#ifdef JPH_ENABLE_ASSERTS
						JPH::AssertFailed = s_PreviousAssert;
#endif
						throw;
					}
					factory.release();
				}
				++s_RegistrationUsers;
			}
			~Registration()
			{
				std::lock_guard lock(s_RegistrationMutex);
				if (!--s_RegistrationUsers)
				{
					JPH::UnregisterTypes();
					delete JPH::Factory::sInstance;
					JPH::Factory::sInstance = nullptr;
					JPH::Trace = s_PreviousTrace;
#ifdef JPH_ENABLE_ASSERTS
					JPH::AssertFailed = s_PreviousAssert;
#endif
				}
			}
			Registration(const Registration&) = delete;
			Registration& operator=(const Registration&) = delete;
		};
		class BroadLayers final : public JPH::BroadPhaseLayerInterface
		{
		public:
			JPH::uint GetNumBroadPhaseLayers() const override
			{
				return 2;
			}
			JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
			{
				return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layer));
			}
		};
		class PairFilter final : public JPH::ObjectLayerPairFilter
		{
		public:
			bool ShouldCollide(JPH::ObjectLayer first, JPH::ObjectLayer second) const override
			{
				return first == 1 || second == 1;
			}
		};
		class BroadFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
		{
		public:
			bool ShouldCollide(JPH::ObjectLayer object, JPH::BroadPhaseLayer broad) const override
			{
				return object == 1 || broad == JPH::BroadPhaseLayer(1);
			}
		};
		JPH::Vec3 Vector(glm::vec3 value)
		{
			return {value.x, value.y, value.z};
		}
		JPH::RVec3 Position(glm::vec3 value)
		{
			return {value.x, value.y, value.z};
		}
		JPH::Quat Rotation(glm::quat value)
		{
			return {value.x, value.y, value.z, value.w};
		}
		glm::vec3 Vector(JPH::Vec3 value)
		{
			return {value.GetX(), value.GetY(), value.GetZ()};
		}
		void Bounded(glm::vec3 value, float bound)
		{
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(value[channel]) || std::abs(value[channel]) > bound)
					throw std::invalid_argument("Physics command vector is nonfinite or exceeds its bound");
		}
		JPH::RefConst<JPH::Shape> Shape(const ColliderComponent& collider)
		{
			JPH::ShapeSettings::ShapeResult result;
			if (collider.Shape == ColliderShape::Box)
			{
				float convex = std::min({0.05f, collider.HalfExtents.x * 0.1f, collider.HalfExtents.y * 0.1f,
										 collider.HalfExtents.z * 0.1f});
				result = JPH::BoxShapeSettings(Vector(collider.HalfExtents), convex).Create();
			}
			else if (collider.Shape == ColliderShape::Sphere)
				result = JPH::SphereShapeSettings(collider.Radius).Create();
			else
				result = JPH::CapsuleShapeSettings(collider.HalfHeight, collider.Radius).Create();
			if (result.HasError())
				throw std::invalid_argument("Cannot create collider: " + std::string(result.GetError().c_str()));
			return result.Get();
		}
		JPH::EMotionType Motion(BodyMotion motion)
		{
			if (motion == BodyMotion::Static)
				return JPH::EMotionType::Static;
			if (motion == BodyMotion::Kinematic)
				return JPH::EMotionType::Kinematic;
			return JPH::EMotionType::Dynamic;
		}
	}

	class PhysicsWorld::Impl
	{
	public:
		explicit Impl(Scene& scene) : m_Scene(scene), m_Jobs(JPH::cMaxPhysicsJobs), m_Temporary(16 * 1024 * 1024)
		{
			m_System.Init(static_cast<JPH::uint>(MaxPhysicsBodies), 0, 65536, 16384, m_BroadLayers, m_BroadFilter,
						  m_PairFilter);
			m_System.SetGravity({0, -9.81f, 0});
			auto settings = m_System.GetPhysicsSettings();
			settings.mPenetrationSlop = 0.0001f;
			m_System.SetPhysicsSettings(settings);
			Synchronize();
			m_System.OptimizeBroadPhase();
		}
		~Impl()
		{
			for (const auto& [id, entry] : m_Entries)
			{
				(void)id;
				Remove(entry.Body);
			}
		}
		void Check() const
		{
			if (m_Faulted)
				throw std::logic_error("Physics world faulted; repair the scene and create a new world");
		}
		struct Entry
		{
			PhysicsBodyDefinition Definition;
			JPH::BodyID Body;
			bool KinematicTarget = false;
		};
		Entry& Resolve(Entity entity)
		{
			Check();
			if (!m_Scene.IsAlive(entity) || !m_Scene.HasComponent<RigidBodyComponent>(entity) ||
				!m_Scene.HasComponent<ColliderComponent>(entity) || !m_Scene.HasComponent<TransformComponent>(entity))
				throw std::invalid_argument("Physics command requires a live body in this scene");
			auto found = m_Entries.find(m_Scene.GetUUID(entity));
			if (found == m_Entries.end() || found->second.Definition.Handle != entity)
				throw std::invalid_argument("Physics body has not been synchronized");
			return found->second;
		}
		void Remove(JPH::BodyID body)
		{
			auto& bodies = m_System.GetBodyInterface();
			bodies.RemoveBody(body);
			bodies.DestroyBody(body);
		}
		void Synchronize()
		{
			Check();
			auto definitions = PreparePhysicsBodies(m_Scene);
			std::set<UUID> present;
			std::map<UUID, JPH::RefConst<JPH::Shape>> shapes;
			for (const auto& definition : definitions)
			{
				present.insert(definition.ID);
				auto found = m_Entries.find(definition.ID);
				if (found == m_Entries.end() || found->second.Definition.Handle != definition.Handle ||
					found->second.Definition.Body != definition.Body ||
					found->second.Definition.Collider != definition.Collider)
					shapes.emplace(definition.ID, Shape(definition.Collider));
			}
			auto& bodies = m_System.GetBodyInterface();
			try
			{
				for (auto position = m_Entries.begin(); position != m_Entries.end();)
					if (!present.contains(position->first))
					{
						Remove(position->second.Body);
						position = m_Entries.erase(position);
					}
					else
						++position;
				for (const auto& definition : definitions)
				{
					auto found = m_Entries.find(definition.ID);
					if (shapes.contains(definition.ID))
					{
						auto velocity = Vector(definition.Body.InitialLinearVelocity);
						JPH::Vec3 angular = JPH::Vec3::sZero();
						if (found != m_Entries.end())
						{
							if (found->second.Definition.Handle == definition.Handle &&
								definition.Body.Motion != BodyMotion::Static &&
								definition.Body.InitialLinearVelocity ==
									found->second.Definition.Body.InitialLinearVelocity)
							{
								velocity = bodies.GetLinearVelocity(found->second.Body);
								angular = bodies.GetAngularVelocity(found->second.Body);
							}
							Remove(found->second.Body);
							m_Entries.erase(found);
						}
						JPH::BodyCreationSettings settings(
							shapes.at(definition.ID), Position(definition.Transform.Position),
							Rotation(definition.Transform.Rotation), Motion(definition.Body.Motion),
							static_cast<JPH::ObjectLayer>(definition.Body.Motion == BodyMotion::Static ? 0 : 1));
						settings.mLinearVelocity = velocity;
						settings.mAngularVelocity = angular;
						settings.mMaxLinearVelocity = 10000;
						settings.mMaxAngularVelocity = 1000;
						settings.mFriction = definition.Body.Friction;
						settings.mRestitution = definition.Body.Restitution;
						settings.mGravityFactor = definition.Body.GravityScale;
						settings.mIsSensor = definition.Body.Sensor;
						settings.mCollideKinematicVsNonDynamic = definition.Body.Sensor;
						settings.mMotionQuality =
							definition.Body.Continuous && definition.Body.Motion == BodyMotion::Dynamic
								? JPH::EMotionQuality::LinearCast
								: JPH::EMotionQuality::Discrete;
						settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
						settings.mMassPropertiesOverride.mMass = definition.Body.Mass;
						auto* body = bodies.CreateBody(settings);
						if (!body)
							throw std::runtime_error("Physics body capacity exhausted");
						auto id = body->GetID();
						try
						{
							m_Entries.emplace(definition.ID, Entry{definition, id, false});
						}
						catch (...)
						{
							bodies.DestroyBody(id);
							throw;
						}
						bodies.AddBody(id, definition.Body.Motion == BodyMotion::Static ? JPH::EActivation::DontActivate
																						: JPH::EActivation::Activate);
					}
					else
					{
						auto& entry = found->second;
						const auto& previous = entry.Definition.Transform;
						if (definition.Transform.Position != previous.Position ||
							definition.Transform.Rotation != previous.Rotation)
							bodies.SetPositionAndRotation(entry.Body, Position(definition.Transform.Position),
														  Rotation(definition.Transform.Rotation),
														  definition.Body.Motion == BodyMotion::Static
															  ? JPH::EActivation::DontActivate
															  : JPH::EActivation::Activate);
						entry.Definition = definition;
					}
				}
			}
			catch (...)
			{
				m_Faulted = true;
				throw;
			}
		}
		void Step()
		{
			Synchronize();
			try
			{
				auto error = m_System.Update(PhysicsWorld::FixedDelta, 1, &m_Temporary, &m_Jobs);
				if (error != JPH::EPhysicsUpdateError::None)
					throw std::runtime_error("Physics contact/pair capacity exceeded");
				std::vector<std::pair<Entity, TransformComponent>> outputs;
				auto& bodies = m_System.GetBodyInterface();
				for (auto& [id, entry] : m_Entries)
				{
					(void)id;
					if (entry.Definition.Body.Motion == BodyMotion::Static)
						continue;
					JPH::RVec3 position;
					JPH::Quat rotation;
					bodies.GetPositionAndRotation(entry.Body, position, rotation);
					TransformComponent output = entry.Definition.Transform;
					output.Position = {static_cast<float>(position.GetX()), static_cast<float>(position.GetY()),
									   static_cast<float>(position.GetZ())};
					output.Rotation = {rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()};
					Bounded(output.Position, 1000000);
					(void)output.GetMatrix();
					outputs.emplace_back(entry.Definition.Handle, output);
					if (entry.KinematicTarget)
					{
						bodies.SetLinearAndAngularVelocity(entry.Body, JPH::Vec3::sZero(), JPH::Vec3::sZero());
						entry.KinematicTarget = false;
					}
				}
				for (const auto& [entity, transform] : outputs)
				{
					m_Scene.GetComponent<TransformComponent>(entity) = transform;
					m_Entries.at(m_Scene.GetUUID(entity)).Definition.Transform = transform;
				}
			}
			catch (...)
			{
				m_Faulted = true;
				throw;
			}
		}
		glm::vec3 GetLinearVelocity(Entity entity)
		{
			return Vector(m_System.GetBodyInterface().GetLinearVelocity(Resolve(entity).Body));
		}
		std::optional<PhysicsRayHit> RayCast(glm::vec3 origin, glm::vec3 displacement)
		{
			Bounded(origin, 1000000);
			Bounded(displacement, 1000000);
			Bounded(origin + displacement, 1000000);
			const double length = glm::length(glm::dvec3(displacement));
			if (length < 1e-6 || length > 1000000)
				throw std::invalid_argument("Ray displacement length must be in [1e-6,1000000]");
			Synchronize();
			const JPH::RRayCast ray(Position(origin), Vector(displacement));
			JPH::RayCastResult result;
			if (!m_System.GetNarrowPhaseQuery().CastRay(ray, result))
				return std::nullopt;
			JPH::BodyLockRead lock(m_System.GetBodyLockInterface(), result.mBodyID);
			if (!lock.Succeeded())
				throw std::runtime_error("Ray hit body is unavailable");
			const auto point = ray.GetPointOnRay(result.mFraction);
			const auto normal = result.mFraction == 0
									? -glm::vec3(glm::dvec3(displacement) / length)
									: Vector(lock.GetBody().GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point));
			for (const auto& [id, entry] : m_Entries)
			{
				(void)id;
				if (entry.Body == result.mBodyID)
					return PhysicsRayHit{entry.Definition.Handle,
										 result.mFraction,
										 {static_cast<float>(point.GetX()), static_cast<float>(point.GetY()),
										  static_cast<float>(point.GetZ())},
										 normal};
			}
			throw std::runtime_error("Ray hit has no scene entity");
		}
		std::vector<Entity> OverlapSphere(glm::vec3 center, float radius)
		{
			if (!std::isfinite(radius) || radius < 0.001f || radius > 10000)
				throw std::invalid_argument("Overlap sphere radius must be in [0.001,10000]");
			Bounded(center, 1000000);
			for (int axis = 0; axis < 3; ++axis)
				if (std::abs(static_cast<double>(center[axis])) + radius > 1000000)
					throw std::invalid_argument("Overlap sphere exceeds world bounds");
			Synchronize();
			const JPH::SphereShape shape(radius);
			return CollectOverlaps(shape, JPH::RMat44::sTranslation(Position(center)), {});
		}
		std::vector<Entity> OverlapBody(Entity entity)
		{
			if (!m_Scene.IsAlive(entity) || !m_Scene.HasComponent<RigidBodyComponent>(entity) ||
				!m_Scene.HasComponent<ColliderComponent>(entity) || !m_Scene.HasComponent<TransformComponent>(entity))
				throw std::invalid_argument("Body overlap requires a live body in this scene");
			Synchronize();
			const auto body = Resolve(entity).Body;
			JPH::RefConst<JPH::Shape> shape;
			JPH::RMat44 transform;
			{
				JPH::BodyLockRead lock(m_System.GetBodyLockInterface(), body);
				if (!lock.Succeeded())
					throw std::runtime_error("Overlap source body is unavailable");
				shape = lock.GetBody().GetShape();
				transform = lock.GetBody().GetCenterOfMassTransform();
			} // Release the lock before querying other bodies; retain owned shape data.
			return CollectOverlaps(*shape, transform, JPH::IgnoreSingleBodyFilter(body));
		}
		std::vector<Entity> CollectOverlaps(const JPH::Shape& shape, JPH::RMat44Arg transform,
											const JPH::BodyFilter& filter)
		{
			class Collector final : public JPH::CollideShapeCollector
			{
			public:
				std::set<JPH::BodyID> Bodies;
				void AddHit(const JPH::CollideShapeResult& hit) override
				{
					Bodies.insert(hit.mBodyID2);
				}
			} collector;
			// Primitive body count is bounded by Synchronize; collect body identities
			// rather than contact points so duplicates cannot grow the result.
			m_System.GetNarrowPhaseQuery().CollideShape(&shape, JPH::Vec3::sReplicate(1), transform,
														JPH::CollideShapeSettings{}, transform.GetTranslation(),
														collector, {}, {}, filter);
			std::vector<Entity> result;
			result.reserve(collector.Bodies.size());
			for (auto entity : m_Scene.GetEntities())
			{
				const auto entry = m_Entries.find(m_Scene.GetUUID(entity));
				if (entry != m_Entries.end() && collector.Bodies.erase(entry->second.Body))
					result.push_back(entity);
			}
			if (!collector.Bodies.empty())
				throw std::runtime_error("Overlap hit has no scene entity");
			return result;
		}
		void SetLinearVelocity(Entity entity, glm::vec3 velocity)
		{
			Bounded(velocity, 10000);
			auto& entry = Resolve(entity);
			if (entry.Definition.Body.Motion == BodyMotion::Static)
				throw std::invalid_argument("Static bodies have no velocity");
			m_System.GetBodyInterface().SetLinearVelocity(entry.Body, Vector(velocity));
			entry.KinematicTarget = false;
		}
		void AddImpulse(Entity entity, glm::vec3 impulse)
		{
			Bounded(impulse, 1000000);
			auto& entry = Resolve(entity);
			if (entry.Definition.Body.Motion != BodyMotion::Dynamic)
				throw std::invalid_argument("Impulses require a dynamic body");
			m_System.GetBodyInterface().AddImpulse(entry.Body, Vector(impulse));
		}
		glm::vec3 GetAngularVelocity(Entity entity)
		{
			return Vector(m_System.GetBodyInterface().GetAngularVelocity(Resolve(entity).Body));
		}
		void SetAngularVelocity(Entity entity, glm::vec3 velocity)
		{
			Bounded(velocity, 1000);
			if (glm::length(glm::dvec3(velocity)) > 1000)
				throw std::invalid_argument("Angular velocity length must not exceed 1000 radians/second");
			auto& entry = Resolve(entity);
			if (entry.Definition.Body.Motion == BodyMotion::Static)
				throw std::invalid_argument("Static bodies have no angular velocity");
			m_System.GetBodyInterface().SetAngularVelocity(entry.Body, Vector(velocity));
			entry.KinematicTarget = false;
		}
		void AddAngularImpulse(Entity entity, glm::vec3 impulse)
		{
			Bounded(impulse, 1000000);
			auto& entry = Resolve(entity);
			if (entry.Definition.Body.Motion != BodyMotion::Dynamic)
				throw std::invalid_argument("Angular impulses require a dynamic body");
			m_System.GetBodyInterface().AddAngularImpulse(entry.Body, Vector(impulse));
		}
		void MoveKinematic(Entity entity, glm::vec3 position, glm::quat rotation)
		{
			TransformComponent target;
			target.Position = position;
			target.Rotation = rotation;
			Bounded(position, 1000000);
			(void)target.GetMatrix();
			auto& entry = Resolve(entity);
			if (entry.Definition.Body.Motion != BodyMotion::Kinematic)
				throw std::invalid_argument("Target movement requires a kinematic body");
			Bounded((position - entry.Definition.Transform.Position) / PhysicsWorld::FixedDelta, 10000);
			m_System.GetBodyInterface().MoveKinematic(entry.Body, Position(position),
													  Rotation(glm::normalize(rotation)), PhysicsWorld::FixedDelta);
			entry.KinematicTarget = true;
		}
		Registration m_Registration;
		Scene& m_Scene;
		BroadLayers m_BroadLayers;
		PairFilter m_PairFilter;
		BroadFilter m_BroadFilter;
		JPH::JobSystemSingleThreaded m_Jobs;
		JPH::TempAllocatorImplWithMallocFallback m_Temporary;
		JPH::PhysicsSystem m_System;
		std::map<UUID, Entry> m_Entries;
		bool m_Faulted = false;
	};
	PhysicsWorld::PhysicsWorld(Scene& scene) : m_Impl(std::make_unique<Impl>(scene))
	{
	}
	PhysicsWorld::~PhysicsWorld() = default;
	void PhysicsWorld::Synchronize()
	{
		m_Impl->Synchronize();
	}
	void PhysicsWorld::Step()
	{
		m_Impl->Step();
	}
	size_t PhysicsWorld::GetBodyCount() const
	{
		return m_Impl->m_Entries.size();
	}
	glm::vec3 PhysicsWorld::GetLinearVelocity(Entity entity) const
	{
		return m_Impl->GetLinearVelocity(entity);
	}
	void PhysicsWorld::SetLinearVelocity(Entity entity, glm::vec3 velocity)
	{
		m_Impl->SetLinearVelocity(entity, velocity);
	}
	void PhysicsWorld::AddImpulse(Entity entity, glm::vec3 impulse)
	{
		m_Impl->AddImpulse(entity, impulse);
	}
	glm::vec3 PhysicsWorld::GetAngularVelocity(Entity entity) const
	{
		return m_Impl->GetAngularVelocity(entity);
	}
	void PhysicsWorld::SetAngularVelocity(Entity entity, glm::vec3 velocity)
	{
		m_Impl->SetAngularVelocity(entity, velocity);
	}
	void PhysicsWorld::AddAngularImpulse(Entity entity, glm::vec3 impulse)
	{
		m_Impl->AddAngularImpulse(entity, impulse);
	}
	void PhysicsWorld::MoveKinematic(Entity entity, glm::vec3 position, glm::quat rotation)
	{
		m_Impl->MoveKinematic(entity, position, rotation);
	}
	std::optional<PhysicsRayHit> PhysicsWorld::RayCast(glm::vec3 origin, glm::vec3 displacement)
	{
		return m_Impl->RayCast(origin, displacement);
	}
	std::vector<Entity> PhysicsWorld::OverlapSphere(glm::vec3 center, float radius)
	{
		return m_Impl->OverlapSphere(center, radius);
	}
	std::vector<Entity> PhysicsWorld::OverlapBody(Entity entity)
	{
		return m_Impl->OverlapBody(entity);
	}
}
