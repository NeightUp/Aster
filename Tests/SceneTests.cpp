#include "Aster/Scene/Scene.h"

#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace
{

	void Check(bool condition)
	{
		if (!condition)
			throw std::runtime_error("Check failed");
	}

	template <typename Exception, typename Function>
	void ExpectThrow(Function&& function)
	{
		try
		{
			function();
		}
		catch (const Exception&)
		{
			return;
		}
		throw std::runtime_error("Expected exception was not thrown");
	}

	struct HealthComponent
	{
		int Value = 100;
	};

	struct TrackedComponent
	{
		explicit TrackedComponent(int& liveCount) : LiveCount(liveCount)
		{
			++LiveCount;
		}
		~TrackedComponent()
		{
			--LiveCount;
		}
		TrackedComponent(const TrackedComponent&) = delete;
		TrackedComponent& operator=(const TrackedComponent&) = delete;
		int& LiveCount;
	};

	struct ThrowingComponent
	{
		explicit ThrowingComponent(bool shouldThrow)
		{
			if (shouldThrow)
				throw std::runtime_error("Intentional constructor failure");
		}
	};

	static_assert(std::is_same_v<decltype(std::declval<const Aster::Scene&>().GetComponent<HealthComponent>({})),
								 const HealthComponent&>);
	static_assert(!std::is_copy_constructible_v<Aster::Scene>);
	static_assert(!std::is_move_constructible_v<Aster::Scene>);
	static_assert(!Aster::SceneComponent<const HealthComponent>);
	static_assert(!Aster::SceneComponent<HealthComponent&>);

	void EmptyScene()
	{
		Aster::Scene scene;
		Check(scene.GetEntityCount() == 0);
		Check(scene.GetEntities().empty());
	}

	void DefaultTag()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		Check(scene.IsAlive(entity));
		Check(scene.GetComponent<Aster::TagComponent>(entity).Tag == "Entity");
	}

	void NamedEntities()
	{
		Aster::Scene scene;
		auto first = scene.CreateEntity("Camera");
		auto second = scene.CreateEntity("");
		auto third = scene.CreateEntity("Camera");
		Check(scene.GetComponent<Aster::TagComponent>(first).Tag == "Camera");
		Check(scene.GetComponent<Aster::TagComponent>(second).Tag.empty());
		Check(first != third);
		Check(scene.GetEntityCount() == 3);
	}

	void DistinctIdentities()
	{
		Aster::Scene first;
		Aster::Scene second;
		auto entity = first.CreateEntity();
		Check(entity != first.CreateEntity());
		Check(entity != second.CreateEntity());
		Check(entity == entity);
	}

	void InvalidHandle()
	{
		Aster::Scene scene;
		Aster::Entity entity;
		Check(!scene.IsAlive(entity));
		Check(!scene.DestroyEntity(entity));
		Check(!scene.HasComponent<HealthComponent>(entity));
		ExpectThrow<std::invalid_argument>([&] { scene.AddComponent<HealthComponent>(entity); });
		ExpectThrow<std::invalid_argument>([&] { scene.GetComponent<HealthComponent>(entity); });
		ExpectThrow<std::invalid_argument>([&] { scene.RemoveComponent<HealthComponent>(entity); });
	}

	void DestroyEntity()
	{
		Aster::Scene scene;
		auto first = scene.CreateEntity();
		auto second = scene.CreateEntity();
		Check(scene.DestroyEntity(first));
		Check(!scene.IsAlive(first));
		Check(!scene.DestroyEntity(first));
		Check(scene.IsAlive(second));
		Check(scene.GetEntityCount() == 1);
	}

	void StaleHandle()
	{
		Aster::Scene scene;
		auto stale = scene.CreateEntity();
		scene.AddComponent<HealthComponent>(stale);
		scene.DestroyEntity(stale);
		auto replacement = scene.CreateEntity();
		Check(stale != replacement);
		Check(!scene.HasComponent<HealthComponent>(stale));
		ExpectThrow<std::invalid_argument>([&] { scene.GetComponent<Aster::TagComponent>(stale); });
		ExpectThrow<std::invalid_argument>([&] { scene.AddComponent<HealthComponent>(stale); });
		Check(!scene.HasComponent<HealthComponent>(replacement));
	}

	void ForeignHandle()
	{
		Aster::Scene first;
		Aster::Scene second;
		auto foreign = first.CreateEntity();
		auto local = second.CreateEntity();
		Check(!second.IsAlive(foreign));
		Check(!second.HasComponent<Aster::TagComponent>(foreign));
		Check(!second.DestroyEntity(foreign));
		ExpectThrow<std::invalid_argument>([&] { second.AddComponent<HealthComponent>(foreign); });
		ExpectThrow<std::invalid_argument>([&] { second.GetComponent<Aster::TagComponent>(foreign); });
		ExpectThrow<std::invalid_argument>([&] { second.RemoveComponent<Aster::TagComponent>(foreign); });
		Check(first.IsAlive(foreign));
		Check(second.IsAlive(local));
	}

	void ComponentRoundTrip()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		auto& health = scene.AddComponent<HealthComponent>(entity, 75);
		Check(health.Value == 75);
		health.Value = 42;
		Check(scene.HasComponent<HealthComponent>(entity));
		Check(scene.GetComponent<HealthComponent>(entity).Value == 42);
	}

	void MissingComponent()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		Check(!scene.HasComponent<HealthComponent>(entity));
		ExpectThrow<std::out_of_range>([&] { scene.GetComponent<HealthComponent>(entity); });
		const auto& readOnly = scene;
		ExpectThrow<std::out_of_range>([&] { readOnly.GetComponent<HealthComponent>(entity); });
	}

	void DuplicateComponent()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		scene.AddComponent<HealthComponent>(entity, 17);
		ExpectThrow<std::logic_error>([&] { scene.AddComponent<HealthComponent>(entity, 99); });
		Check(scene.GetComponent<HealthComponent>(entity).Value == 17);
	}

	void RemoveComponent()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		Check(!scene.RemoveComponent<HealthComponent>(entity));
		scene.AddComponent<HealthComponent>(entity);
		Check(scene.RemoveComponent<HealthComponent>(entity));
		Check(!scene.HasComponent<HealthComponent>(entity));
		Check(!scene.RemoveComponent<HealthComponent>(entity));
		scene.AddComponent<HealthComponent>(entity, 11);
		Check(scene.GetComponent<HealthComponent>(entity).Value == 11);
		Check(scene.RemoveComponent<Aster::TagComponent>(entity));
		Check(scene.IsAlive(entity));
	}

	void ConstAccess()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Read only");
		const Aster::Scene& readOnly = scene;
		Check(readOnly.IsAlive(entity));
		Check(readOnly.HasComponent<Aster::TagComponent>(entity));
		Check(readOnly.GetComponent<Aster::TagComponent>(entity).Tag == "Read only");
		ExpectThrow<std::invalid_argument>([&] { readOnly.GetComponent<Aster::TagComponent>({}); });
	}

	void StableReferences()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		auto* health = &scene.AddComponent<HealthComponent>(entity, 31);
		for (int index = 0; index < 4096; ++index)
			scene.AddComponent<HealthComponent>(scene.CreateEntity(), index);
		Check(health == &scene.GetComponent<HealthComponent>(entity));
		Check(health->Value == 31);
	}

	void MoveOnlyComponent()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity();
		auto value = std::make_unique<int>(91);
		scene.AddComponent<std::unique_ptr<int>>(entity, std::move(value));
		Check(!value);
		Check(*scene.GetComponent<std::unique_ptr<int>>(entity) == 91);
		auto duplicate = std::make_unique<int>(21);
		ExpectThrow<std::logic_error>([&] { scene.AddComponent<std::unique_ptr<int>>(entity, std::move(duplicate)); });
		Check(duplicate && *duplicate == 21);
	}

	void ConstructorFailure()
	{
		Aster::Scene scene;
		auto first = scene.CreateEntity();
		ExpectThrow<std::runtime_error>([&] { scene.AddComponent<ThrowingComponent>(first, true); });
		Check(!scene.HasComponent<ThrowingComponent>(first));
		scene.AddComponent<ThrowingComponent>(first, false);
		auto second = scene.CreateEntity();
		ExpectThrow<std::runtime_error>([&] { scene.AddComponent<ThrowingComponent>(second, true); });
		Check(scene.HasComponent<ThrowingComponent>(first));
		Check(!scene.HasComponent<ThrowingComponent>(second));
		Check(scene.GetEntityCount() == 2);
	}

	void ComponentDestruction()
	{
		int liveCount = 0;
		Aster::Scene scene;
		auto first = scene.CreateEntity();
		auto second = scene.CreateEntity();
		scene.AddComponent<TrackedComponent>(first, liveCount);
		scene.AddComponent<TrackedComponent>(second, liveCount);
		Check(liveCount == 2);
		scene.RemoveComponent<TrackedComponent>(first);
		Check(liveCount == 1);
		scene.DestroyEntity(second);
		Check(liveCount == 0);
	}

	void SceneDestruction()
	{
		int liveCount = 0;
		{
			Aster::Scene scene;
			for (int index = 0; index < 64; ++index)
				scene.AddComponent<TrackedComponent>(scene.CreateEntity(), liveCount);
			Check(liveCount == 64);
		}
		Check(liveCount == 0);
	}

	void SnapshotOrder()
	{
		Aster::Scene scene;
		auto first = scene.CreateEntity();
		auto removed = scene.CreateEntity();
		auto third = scene.CreateEntity();
		scene.DestroyEntity(removed);
		auto fourth = scene.CreateEntity();
		Check(scene.GetEntities() == std::vector<Aster::Entity>{first, third, fourth});
	}

	void SnapshotMutation()
	{
		Aster::Scene scene;
		for (int index = 0; index < 10; ++index)
			scene.CreateEntity();
		auto snapshot = scene.GetEntities();
		for (auto entity : snapshot)
		{
			Check(scene.DestroyEntity(entity));
			scene.CreateEntity();
		}
		Check(snapshot.size() == 10);
		Check(scene.GetEntityCount() == 10);
		for (auto entity : snapshot)
			Check(!scene.IsAlive(entity));
	}

	void SceneIdentityAfterDestruction()
	{
		Aster::Entity stale;
		{
			Aster::Scene scene;
			stale = scene.CreateEntity();
		}
		Aster::Scene replacement;
		auto current = replacement.CreateEntity();
		Check(stale != current);
		Check(!replacement.IsAlive(stale));
	}

	void EntityChurn()
	{
		Aster::Scene scene;
		for (int index = 0; index < 10000; ++index)
		{
			auto entity = scene.CreateEntity();
			scene.AddComponent<HealthComponent>(entity, index);
			Check(scene.GetComponent<HealthComponent>(entity).Value == index);
			Check(scene.DestroyEntity(entity));
			Check(!scene.IsAlive(entity));
		}
		Check(scene.GetEntityCount() == 0);
	}

	struct TestCase
	{
		std::string_view Name;
		void (*Run)();
	};

	constexpr std::array Tests{TestCase{"EmptyScene", EmptyScene},
							   TestCase{"DefaultTag", DefaultTag},
							   TestCase{"NamedEntities", NamedEntities},
							   TestCase{"DistinctIdentities", DistinctIdentities},
							   TestCase{"InvalidHandle", InvalidHandle},
							   TestCase{"DestroyEntity", DestroyEntity},
							   TestCase{"StaleHandle", StaleHandle},
							   TestCase{"ForeignHandle", ForeignHandle},
							   TestCase{"ComponentRoundTrip", ComponentRoundTrip},
							   TestCase{"MissingComponent", MissingComponent},
							   TestCase{"DuplicateComponent", DuplicateComponent},
							   TestCase{"RemoveComponent", RemoveComponent},
							   TestCase{"ConstAccess", ConstAccess},
							   TestCase{"StableReferences", StableReferences},
							   TestCase{"MoveOnlyComponent", MoveOnlyComponent},
							   TestCase{"ConstructorFailure", ConstructorFailure},
							   TestCase{"ComponentDestruction", ComponentDestruction},
							   TestCase{"SceneDestruction", SceneDestruction},
							   TestCase{"SnapshotOrder", SnapshotOrder},
							   TestCase{"SnapshotMutation", SnapshotMutation},
							   TestCase{"SceneIdentityAfterDestruction", SceneIdentityAfterDestruction},
							   TestCase{"EntityChurn", EntityChurn}};

} // namespace

int main(int argc, char** argv)
{
	if (argc != 2)
	{
		std::cerr << "Usage: AsterSceneTests <test-name>\n";
		return 2;
	}
	for (const auto& test : Tests)
	{
		if (test.Name != argv[1])
			continue;
		try
		{
			test.Run();
			std::cout << "PASS " << test.Name << '\n';
			return 0;
		}
		catch (const std::exception& error)
		{
			std::cerr << "FAIL " << test.Name << ": " << error.what() << '\n';
			return 1;
		}
	}
	std::cerr << "Unknown test: " << argv[1] << '\n';
	return 2;
}
