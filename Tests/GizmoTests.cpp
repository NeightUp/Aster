#include "Aster/Editor/TransformGizmo.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>
#include <string_view>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Gizmo gesture check failed at line " + std::to_string(location.line()));
	}
	struct GuiSession
	{
		GuiSession()
		{
			ImGui::CreateContext();
		}
		~GuiSession()
		{
			ImGui::DestroyContext();
		}
	};
}

int main(int argc, char** argv)
{
	try
	{
		const bool validation = argc == 2 && std::string_view(argv[1]) == "--require-validation";
		if (argc > 2 || (argc == 2 && !validation))
			throw std::invalid_argument("Usage: AsterGizmoTests [--require-validation]");
		Aster::VulkanContext context(nullptr, {validation});
		GuiSession session;
		auto& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = {512, 512};
		io.DeltaTime = 1.0f / 60;
		io.ConfigInputTrickleEventQueue = false;
		Aster::GuiRenderer renderer(context.GetRHIDevice());
		Aster::SceneViewport viewport(context.GetRHIDevice(), renderer);
		viewport.Resize(512, 512);
		{
			const auto front = viewport.GetView();
			const auto focus = viewport.GetEditorFocus();
			const auto distance = viewport.GetEditorDistance();
			viewport.SetSceneCamera(true);
			viewport.SetEditorOrientation(0.65f, 0.5f);
			Check(!viewport.IsSceneCameraRequested() && viewport.GetView() != front);
			Check(viewport.GetEditorFocus() == focus && viewport.GetEditorDistance() == distance);
			const auto overview = viewport.GetView();
			for (const auto orientation :
				 {glm::vec2(0, 1.6f), glm::vec2(0, -1.6f), glm::vec2(std::numeric_limits<float>::quiet_NaN(), 0)})
			{
				bool rejected = false;
				try
				{
					viewport.SetEditorOrientation(orientation.x, orientation.y);
				}
				catch (const std::invalid_argument&)
				{
					rejected = true;
				}
				Check(rejected && viewport.GetView() == overview);
			}
			viewport.SetEditorOrientation(0, 0);
			Check(viewport.GetView() == front);
		}
		{
			const auto editorView = viewport.GetView();
			auto equal = [](const glm::mat4& left, const glm::mat4& right)
			{
				for (int column = 0; column < 4; ++column)
					for (int row = 0; row < 4; ++row)
						Check(std::abs(left[column][row] - right[column][row]) < 1e-5f);
			};
			auto cameras = std::make_unique<Aster::Scene>();
			const auto first = cameras->CreateEntity();
			auto camera = cameras->AddComponent<Aster::CameraComponent>(first);
			camera.VerticalFovRadians = 1.1f;
			camera.NearClip = 0.25f;
			camera.FarClip = 50;
			cameras->GetComponent<Aster::CameraComponent>(first) = camera;
			auto transform = cameras->AddComponent<Aster::TransformComponent>(first);
			transform.Position = {2, 3, 8};
			transform.Rotation = glm::angleAxis(0.2f, glm::vec3(0, 1, 0));
			cameras->GetComponent<Aster::TransformComponent>(first) = transform;
			const auto firstID = cameras->GetUUID(first);
			viewport.Update(*cameras, std::filesystem::current_path());
			viewport.SetSceneCamera(true);
			Check(viewport.IsSceneCameraRequested() && viewport.IsUsingSceneCamera());
			equal(viewport.GetView(), transform.GetViewMatrix());
			equal(viewport.GetProjection(), camera.GetProjection(1));
			for (bool invalidTransform : {false, true})
			{
				if (invalidTransform)
					cameras->GetComponent<Aster::TransformComponent>(first).Position.x =
						std::numeric_limits<float>::quiet_NaN();
				else
					cameras->GetComponent<Aster::CameraComponent>(first).VerticalFovRadians = 0;
				bool rejectedCamera = false;
				try
				{
					viewport.Update(*cameras, std::filesystem::current_path());
				}
				catch (const std::invalid_argument&)
				{
					rejectedCamera = true;
				}
				Check(rejectedCamera);
				equal(viewport.GetView(), transform.GetViewMatrix());
				cameras->GetComponent<Aster::CameraComponent>(first) = camera;
				cameras->GetComponent<Aster::TransformComponent>(first) = transform;
			}
			viewport.Navigate({50, 20}, {15, 5}, 2);
			equal(viewport.GetView(), transform.GetViewMatrix());
			bool rejected = false;
			try
			{
				viewport.Navigate({std::numeric_limits<float>::quiet_NaN(), 0}, {0, 0}, 0);
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			Check(rejected);
			viewport.Resize(512, 256);
			equal(viewport.GetProjection(), camera.GetProjection(2));
			viewport.Resize(512, 512);
			const auto saved = Aster::SceneSerializer::Serialize(*cameras);
			cameras.reset();
			equal(viewport.GetView(), transform.GetViewMatrix()); // No retained scene/component pointers.
			cameras = Aster::SceneSerializer::Deserialize(saved);
			const auto restored = cameras->FindEntity(firstID);
			transform.Position = {4, 2, 10};
			cameras->GetComponent<Aster::TransformComponent>(restored) = transform;
			viewport.Update(*cameras, std::filesystem::current_path());
			equal(viewport.GetView(), transform.GetViewMatrix());
			cameras->RemoveComponent<Aster::CameraComponent>(restored);
			viewport.Update(*cameras, std::filesystem::current_path());
			Check(viewport.IsSceneCameraRequested() && !viewport.IsUsingSceneCamera());
			equal(viewport.GetView(), editorView);
			viewport.SetSceneCamera(false);
			Check(!viewport.IsSceneCameraRequested());
			viewport.Navigate({25, -10}, {0, 0}, 0);
			const glm::vec3 forward =
				-glm::vec3(std::sin(-0.25f) * std::cos(-0.1f), std::sin(-0.1f), std::cos(-0.25f) * std::cos(-0.1f));
			equal(viewport.GetView(), glm::lookAtRH(-5.0f * forward, glm::vec3(0), glm::vec3(0, 1, 0)));
			const float distance = 5 * std::exp(-0.3f);
			const auto right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
			const auto up = glm::cross(right, forward);
			const auto center = (-64.0f * right - 32.0f * up) * (distance / 512);
			viewport.Navigate({0, 0}, {64, -32}, 2);
			equal(viewport.GetView(), glm::lookAtRH(center - distance * forward, center, glm::vec3(0, 1, 0)));
			const auto navigated = viewport.GetViewProjection();
			for (int invalidChannel = 0; invalidChannel < 7; ++invalidChannel)
			{
				glm::vec2 orbit(5, 5), pan(10, 10);
				float zoom = 1;
				if (invalidChannel < 2)
					orbit[invalidChannel] = std::numeric_limits<float>::quiet_NaN();
				else if (invalidChannel < 4)
					pan[invalidChannel - 2] = std::numeric_limits<float>::infinity();
				else if (invalidChannel == 4)
					zoom = std::numeric_limits<float>::quiet_NaN();
				else
					pan[invalidChannel - 5] = std::numeric_limits<float>::max();
				bool rejectedNavigation = false;
				try
				{
					viewport.Navigate(orbit, pan, zoom);
				}
				catch (const std::invalid_argument&)
				{
					rejectedNavigation = true;
				}
				Check(rejectedNavigation);
				equal(viewport.GetViewProjection(), navigated);
			}
			viewport.Navigate({0, 0}, {0, 0}, 0);
			equal(viewport.GetViewProjection(), navigated);
			viewport.Navigate({-25, 10}, {0, 0}, 0);
			viewport.FrameAll();
			equal(viewport.GetView(), editorView);
			viewport.ClearScene();
		}
		Aster::TransformGizmo gizmo;
		Aster::Scene source;
		const auto entity = source.CreateEntity("Mirrored gesture target");
		auto& transform = source.AddComponent<Aster::TransformComponent>(entity);
		transform.Scale = {-2, 3, 4};
		transform.Rotation = glm::angleAxis(0.4f, glm::vec3(0, 1, 0));
		const auto id = source.GetUUID(entity);
		const auto selection = id.ToString();
		Aster::SceneDocument document;
		document.Load(Aster::SceneSerializer::Serialize(source));
		const auto baseline = document.Save();
		auto* device = context.GetRHIDevice();
		nvrhi::TextureDesc desc;
		desc.setWidth(512)
			.setHeight(512)
			.setFormat(nvrhi::Format::RGBA8_UNORM)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto image = device->createTexture(desc);
		if (!image)
			throw std::runtime_error("Cannot allocate gesture test image");
		auto framebuffer = device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(image));
		if (!framebuffer)
			throw std::runtime_error("Cannot allocate gesture test framebuffer");
		auto frame = [&](float x, float y, bool down, bool escape = false, bool showSelection = true)
		{
			io.AddMousePosEvent(x, y);
			io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
			io.AddKeyEvent(ImGuiKey_Escape, escape);
			ImGui::NewFrame();
			gizmo.BeginFrame(document);
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({512, 512});
			ImGui::Begin("Canvas", nullptr,
						 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
			gizmo.Draw(document, showSelection ? std::string_view(selection) : std::string_view{}, viewport, {0, 0},
					   {512, 512});
			ImGui::End();
			gizmo.EndFrame(document);
			ImGui::Render();
			auto commands = device->createCommandList();
			Aster::CommandRecording recording(device, commands);
			commands->clearTextureFloat(image, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			renderer.Draw(commands, framebuffer, *ImGui::GetDrawData());
			recording.Submit();
			if (!device->waitForIdle())
				throw std::runtime_error("Gesture test rendering did not complete");
			device->runGarbageCollection();
		};
		frame(280, 256, false);
		frame(280, 256, false);
		frame(280, 256, true);
		Check(gizmo.IsActive() && document.IsTransactionActive());
		frame(310, 256, true);
		frame(330, 256, true);
		Check(document.Save() != baseline && !document.CanUndo());
		frame(330, 256, false);
		Check(!gizmo.IsActive() && !document.IsTransactionActive());
		const auto moved = document.Save();
		const auto movedTransform =
			document.GetScene().GetComponent<Aster::TransformComponent>(document.GetScene().FindEntity(id));
		Check(movedTransform.Position.x > 0.1f && movedTransform.Scale == transform.Scale &&
			  movedTransform.Rotation == transform.Rotation);
		Check(document.Undo() && document.Save() == baseline && !document.CanUndo());
		frame(280, 256, false);
		frame(280, 256, true);
		frame(320, 256, true);
		Check(document.Save() != baseline && document.IsTransactionActive());
		frame(320, 256, true, true);
		Check(document.Save() == baseline && !document.IsTransactionActive() && !gizmo.IsActive());
		frame(340, 256, true);
		Check(document.Save() == baseline && !document.IsTransactionActive());
		frame(340, 256, false);
		Check(document.CanRedo() && document.Redo() && document.Save() == moved);
		Check(document.Undo());
		frame(280, 256, false);
		Check(gizmo.IsHovered());
		frame(280, 256, false, false, false);
		Check(!gizmo.IsHovered());
		for (auto operation : {Aster::GizmoOperation::Rotate, Aster::GizmoOperation::Scale})
		{
			gizmo.SetOperation(operation);
			float hitX = 0, hitY = 0;
			bool found = false;
			for (int radius : {0, 25, 40, 55, 70})
			{
				if (radius == 0 && operation == Aster::GizmoOperation::Rotate)
					continue;
				for (int angle = 0; angle < 16; ++angle)
				{
					const float radians = static_cast<float>(angle) * 6.2831853f / 16;
					hitX = 256 + static_cast<float>(radius) * std::cos(radians);
					hitY = 256 + static_cast<float>(radius) * std::sin(radians);
					frame(hitX, hitY, false);
					if (gizmo.IsHovered())
					{
						found = true;
						break;
					}
				}
				if (found)
					break;
			}
			Check(found);
			frame(hitX, hitY, true);
			Check(gizmo.IsActive() && document.IsTransactionActive());
			bool rejected = false;
			try
			{
				gizmo.SetOperation(Aster::GizmoOperation::Translate);
			}
			catch (const std::logic_error&)
			{
				rejected = true;
			}
			Check(rejected);
			frame(hitX + 20, hitY + 20, true);
			frame(hitX + 35, hitY + 15, true);
			frame(hitX + 35, hitY + 15, false);
			const auto edited = document.Save();
			if (edited == baseline)
				std::cerr << "Unchanged operation=" << static_cast<int>(operation) << " at " << hitX << ',' << hitY
						  << '\n';
			Check(edited != baseline && !gizmo.IsActive());
			const auto result =
				document.GetScene().GetComponent<Aster::TransformComponent>(document.GetScene().FindEntity(id));
			Check(result.Position == transform.Position);
			if (operation == Aster::GizmoOperation::Rotate)
				Check(result.Scale == transform.Scale &&
					  glm::abs(glm::dot(glm::normalize(result.Rotation), glm::normalize(transform.Rotation))) <
						  0.9999f);
			else
				Check(result.Rotation == transform.Rotation && result.Scale.x < 0 && result.Scale.y > 0 &&
					  result.Scale.z > 0 && result.Scale != transform.Scale);
			Check(document.Undo() && document.Save() == baseline && !document.CanUndo());
			Check(document.Redo() && document.Save() == edited);
			Check(document.Undo() && document.Save() == baseline);
			frame(hitX, hitY, false);
			frame(hitX, hitY, true);
			Check(gizmo.IsActive());
			frame(hitX + 20, hitY + 20, true);
			frame(hitX + 20, hitY + 20, true, true);
			Check(document.Save() == baseline && !gizmo.IsActive());
			frame(hitX, hitY, false);
			Check(document.CanRedo());
		}
		Check(context.GetErrorCount() == 0);
		std::cout << "Gizmo drag, grouped undo, signed transforms, Escape cancellation and redo preservation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
