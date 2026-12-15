#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/SceneViewport.h"
#include "Aster/Input/InputState.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include <iostream>
#include <memory>
#include <source_location>
#include <stdexcept>
#include <string_view>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Viewport capture check failed at line " + std::to_string(location.line()));
	}
	template <typename Exception, typename Operation>
	void Rejected(Operation&& operation, std::string_view message)
	{
		try
		{
			operation();
		}
		catch (const Exception& error)
		{
			Check(std::string_view(error.what()).find(message) != std::string_view::npos);
			return;
		}
		throw std::runtime_error("Expected GUI ownership/input rejection");
	}
	struct GuiSession
	{
		GuiSession() : Previous(ImGui::GetCurrentContext()), Context(ImGui::CreateContext())
		{
			ImGui::SetCurrentContext(Context);
		}
		~GuiSession()
		{
			ImGui::DestroyContext(Context);
			ImGui::SetCurrentContext(Previous);
		}
		GuiSession(const GuiSession&) = delete;
		GuiSession& operator=(const GuiSession&) = delete;
		ImGuiContext* Previous;
		ImGuiContext* Context;
	};
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		if (arguments.size() < 2 || arguments.size() > 3 ||
			(arguments.size() == 3 && arguments[2] != "--require-validation"))
			throw std::invalid_argument("Usage: AsterViewportCaptureTests <example-root> [--require-validation]");
		Aster::VulkanContext context(nullptr, {arguments.size() == 3});
		auto* device = context.GetRHIDevice();
		Check(ImGui::GetCurrentContext() == nullptr);
		Rejected<std::invalid_argument>([] { Aster::GuiRenderer invalid(nullptr); }, "graphics device");
		Rejected<std::logic_error>([&] { Aster::GuiRenderer invalid(device); }, "current ImGui context");
		GuiSession session;
		ImGui::GetIO().IniFilename = nullptr;
		{
			auto owned = std::make_unique<Aster::GuiRenderer>(device);
			Rejected<std::logic_error>([&] { Aster::GuiRenderer duplicate(device); }, "already has a renderer");
			{
				GuiSession other;
				ImGui::GetIO().IniFilename = nullptr;
				ImDrawData unused;
				Rejected<std::logic_error>([&] { owned->Draw(nullptr, nullptr, unused); }, "owning ImGui context");
				Rejected<std::logic_error>([&] { owned->PrepareReadback(); }, "owning ImGui context");
				Rejected<std::logic_error>([&] { owned->VerifyReadback({}); }, "owning ImGui context");
				owned.reset();
				Check(ImGui::GetCurrentContext() == other.Context);
				Check(ImGui::GetIO().BackendRendererName == nullptr && ImGui::GetIO().BackendFlags == 0);
			}
			Check(ImGui::GetCurrentContext() == session.Context);
			Check(ImGui::GetIO().BackendRendererName == nullptr && ImGui::GetIO().BackendFlags == 0);
		}
		{
			auto owned = std::make_unique<Aster::GuiRenderer>(device);
			ImGui::SetCurrentContext(nullptr);
			Rejected<std::logic_error>([&] { owned->PrepareReadback(); }, "owning ImGui context");
			owned.reset();
			Check(ImGui::GetCurrentContext() == nullptr);
			ImGui::SetCurrentContext(session.Context);
			Check(ImGui::GetIO().BackendRendererName == nullptr && ImGui::GetIO().BackendFlags == 0);
		}
		Aster::GuiRenderer gui(device);
		ImDrawData unused;
		Rejected<std::invalid_argument>([&] { gui.Draw(nullptr, nullptr, unused); }, "command list and framebuffer");
		Aster::SceneViewport viewport(device, gui);
		auto unavailable = [&]
		{
			bool rejected = false;
			try
			{
				(void)viewport.Capture();
			}
			catch (const std::runtime_error&)
			{
				rejected = true;
			}
			Check(rejected);
		};
		unavailable();
		viewport.Resize(257, 129); // Exercise staging row padding.
		unavailable();
		Aster::Scene scene;
		const auto camera = scene.CreateEntity("Camera");
		scene.AddComponent<Aster::CameraComponent>(camera);
		scene.AddComponent<Aster::TransformComponent>(camera).Position = {0, 0, 3};
		const auto mesh = scene.CreateEntity("Triangle");
		scene.AddComponent<Aster::TransformComponent>(mesh).Position = {-0.3f, -0.3f, 0};
		scene.AddComponent<Aster::MeshRendererComponent>(mesh).AssetPath = "Assets/Triangle.glb";
		viewport.Update(scene, Aster::PathFromUTF8(arguments[1]));
		viewport.SetSceneCamera(false);
		Check(!viewport.IsUsingSceneCamera());
		viewport.SetPlayback(true);
		Check(viewport.IsUsingSceneCamera() && !viewport.IsSceneCameraRequested());
		viewport.SetPlayback(false);
		Check(!viewport.IsUsingSceneCamera());
		viewport.SetPlayback(true);
		auto draw = [&]
		{
			auto commands = device->createCommandList();
			Aster::CommandRecording recording(device, commands);
			viewport.Draw(commands);
			recording.Submit();
			Check(device->waitForIdle());
		};
		draw();
		const auto full = viewport.Capture();
		Check(full.Width == 257 && full.Height == 129 && full.RGBA.size() == 257 * 129 * 4);
		const auto center = (static_cast<size_t>(64) * full.Width + 128) * 4;
		Check(full.RGBA[center] != full.RGBA[0] || full.RGBA[center + 1] != full.RGBA[1] ||
			  full.RGBA[center + 2] != full.RGBA[2]);
		const auto small = viewport.Capture(64);
		Check(small.Width == 64 && small.Height == 32 && small.RGBA.size() == 64 * 32 * 4);
		for (size_t y = 0; y < small.Height; ++y)
			for (size_t x = 0; x < small.Width; ++x)
				for (size_t channel = 0; channel < 4; ++channel)
					Check(
						small.RGBA[(y * small.Width + x) * 4 + channel] ==
						full.RGBA[((y * full.Height / small.Height) * full.Width + (x * full.Width / small.Width)) * 4 +
								  channel]);
		Check(viewport.Capture(1).RGBA.size() == 4);
		for (uint32_t edge : {0u, 1025u, UINT32_MAX})
		{
			bool rejected = false;
			try
			{
				(void)viewport.Capture(edge);
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			Check(rejected);
		}
		const auto snapshot = full.RGBA;
		// Move this asymmetric triangle above the center. Its projected centroid
		// must occupy the top-left-origin row, not the vertically mirrored row.
		scene.GetComponent<Aster::TransformComponent>(mesh).Position.y = 0.3f;
		viewport.Update(scene, Aster::PathFromUTF8(arguments[1]));
		unavailable();
		draw();
		const auto shifted = viewport.Capture();
		const auto clip = viewport.GetViewProjection() * glm::vec4(1.0f / 3 - 0.3f, 1.0f / 3 + 0.3f, 0, 1);
		const auto x = static_cast<size_t>((clip.x / clip.w * 0.5f + 0.5f) * static_cast<float>(shifted.Width));
		const auto y = static_cast<size_t>((clip.y / clip.w * 0.5f + 0.5f) * static_cast<float>(shifted.Height));
		Check(x < shifted.Width && y < shifted.Height / 2);
		Aster::InputState picking;
		picking.SetViewport({{80, 120}, {514, 258}, viewport.GetViewProjection()});
		picking.SetCursorPosition(glm::dvec2(80, 120) +
								  glm::dvec2(clip.x / clip.w * 0.5f + 0.5f, clip.y / clip.w * 0.5f + 0.5f) *
									  glm::dvec2(514, 258));
		const auto ray = picking.GetCursorRay();
		Check(ray.has_value());
		const auto hit = ray->Origin + ray->Direction * (-ray->Origin.z / ray->Direction.z);
		Check(glm::length(hit - glm::dvec3(1.0 / 3 - 0.3, 1.0 / 3 + 0.3, 0)) < 0.0001);

		const auto projected = (y * shifted.Width + x) * 4;
		const auto mirrored = ((shifted.Height - 1 - y) * shifted.Width + x) * 4;
		bool visible = false;
		for (size_t channel = 0; channel < 3; ++channel)
		{
			visible = visible || shifted.RGBA[projected + channel] != shifted.RGBA[channel];
			Check(shifted.RGBA[mirrored + channel] == shifted.RGBA[channel]);
		}
		Check(visible);
		viewport.Resize(32, 64);
		unavailable();
		draw();
		Check(viewport.Capture().Width == 32 && viewport.Capture().Height == 64);
		Check(viewport.Capture(16).Width == 8 && viewport.Capture(16).Height == 16);
		viewport.ClearScene();
		unavailable();
		Check(full.RGBA == snapshot); // No retained staging mapping or renderer memory.
		Check(context.GetErrorCount() == 0);
		std::cout << "Viewport GPU capture, row pitch, sampling, bounds and owned snapshots passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
