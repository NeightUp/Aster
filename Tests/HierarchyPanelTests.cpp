#include "Aster/Editor/HierarchyPanel.h"
#include <imgui.h>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Hierarchy check failed at line " + std::to_string(location.line()));
	}
	class Context
	{
	public:
		Context()
		{
			m_Previous = ImGui::GetCurrentContext();
			m_Context = ImGui::CreateContext();
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.DisplaySize = {640, 480};
			io.DeltaTime = 1.0f / 60;
			io.ConfigInputTrickleEventQueue = false;
			unsigned char* pixels = nullptr;
			int width = 0, height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		}
		~Context()
		{
			ImGui::DestroyContext(m_Context);
			ImGui::SetCurrentContext(m_Previous);
		}
		Context(const Context&) = delete;
		Context& operator=(const Context&) = delete;

	private:
		ImGuiContext* m_Previous = nullptr;
		ImGuiContext* m_Context = nullptr;
	};
	struct FrameResult
	{
		Aster::HierarchyDrawResult Hierarchy;
		ImVec2 Origin;
		float RowHeight, Scroll;
		int Vertices;
	};
}

int main()
{
	try
	{
		Aster::Scene source;
		for (int index = 0; index < 10000; ++index)
		{
			const auto entity = source.CreateEntity(index < 2 ? "Same##literal" : "Entity " + std::to_string(index));
			if (index == 2)
				source.RemoveComponent<Aster::TagComponent>(entity);
		}
		Aster::SceneDocument document;
		document.Load(Aster::SceneSerializer::Serialize(source));
		const auto baseline = document.Save();
		const auto revision = document.GetRevision();
		Aster::PlaySession play;
		Aster::EditorSceneSnapshot cache;
		const auto& snapshot = cache.Refresh(document, play);
		std::string selection;
		bool rejected = false;
		try
		{
			Aster::DrawHierarchy(snapshot, selection);
		}
		catch (const std::logic_error&)
		{
			rejected = true;
		}
		Check(rejected);
		Context context;
		auto& io = ImGui::GetIO();
		auto frame = [&](float scroll = -1, ImVec2 mouse = {-1000, -1000}, bool down = false, bool disabled = false,
						 const Aster::EditorSceneSnapshotData* data = nullptr)
		{
			io.AddMousePosEvent(mouse.x, mouse.y);
			io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
			ImGui::NewFrame();
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({320, 200});
			ImGui::SetNextWindowScroll({0, scroll});
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
			ImGui::Begin("List", nullptr,
						 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
							 ImGuiWindowFlags_NoBackground);
			FrameResult result{};
			result.Origin = ImGui::GetCursorScreenPos();
			result.RowHeight = ImGui::GetTextLineHeightWithSpacing();
			result.Scroll = ImGui::GetScrollY();
			ImGui::BeginDisabled(disabled);
			result.Hierarchy = Aster::DrawHierarchy(data ? *data : snapshot, selection);
			ImGui::EndDisabled();
			ImGui::End();
			ImGui::PopStyleVar();
			ImGui::Render();
			result.Vertices = ImGui::GetDrawData()->TotalVtxCount;
			return result;
		};
		frame(0);
		const auto top = frame(0);
		Check(top.Hierarchy.SubmittedRows > 0 && top.Hierarchy.SubmittedRows < 30 && top.Vertices < 5000);
		auto click = [&](ImVec2 point, bool disabled = false)
		{
			frame(-1, point, false, disabled);
			frame(-1, point, true, disabled);
			return frame(-1, point, false, disabled);
		};
		const ImVec2 firstPoint{20, top.Origin.y + top.RowHeight * 0.5f};
		Check(click(firstPoint).Hierarchy.SelectionChanged);
		Check(selection == snapshot.Document["entities"][0]["id"].get<std::string>());
		Check(!click(firstPoint).Hierarchy.SelectionChanged);
		Check(click({20, firstPoint.y + top.RowHeight}).Hierarchy.SelectionChanged);
		Check(selection == snapshot.Document["entities"][1]["id"].get<std::string>());
		click({20, firstPoint.y + 2 * top.RowHeight}, true);
		Check(selection == snapshot.Document["entities"][1]["id"].get<std::string>());
		Check(click({20, firstPoint.y + 2 * top.RowHeight}).Hierarchy.SelectionChanged);
		Check(selection == snapshot.Document["entities"][2]["id"].get<std::string>());
		const auto middle = frame(1000 * top.RowHeight);
		Check(middle.Scroll > 0 && middle.Hierarchy.SubmittedRows < 30);
		const ImVec2 middlePoint{20, middle.Origin.y + 1000 * middle.RowHeight + middle.RowHeight * 0.5f};
		Check(click(middlePoint).Hierarchy.SelectionChanged);
		Check(selection == snapshot.Document["entities"][1000]["id"].get<std::string>());
		const auto selected = selection;
		Check(!frame(0).Hierarchy.SelectionChanged && selection == selected); // Offscreen UUID is retained.
		const auto bottom = frame(10000 * top.RowHeight);
		Check(bottom.Hierarchy.SubmittedRows < 30);
		const ImVec2 lastPoint{20, bottom.Origin.y + 9999 * bottom.RowHeight + bottom.RowHeight * 0.5f};
		Check(click(lastPoint).Hierarchy.SelectionChanged);
		Check(selection == snapshot.Document["entities"][9999]["id"].get<std::string>());
		Check(document.GetSnapshot() == baseline && document.GetRevision() == revision && !document.CanUndo());

		// Hash markers in names must render literally, not act as ImGui ID syntax.
		Aster::Scene literal;
		const auto label = literal.CreateEntity("");
		Aster::SceneDocument labelDocument;
		labelDocument.Load(Aster::SceneSerializer::Serialize(literal));
		Aster::EditorSceneSnapshot labelCache;
		const auto& emptyLabel = labelCache.Refresh(labelDocument, play);
		selection.clear();
		frame(0, {-1000, -1000}, false, false, &emptyLabel);
		const auto emptyVertices = frame(0, {-1000, -1000}, false, false, &emptyLabel).Vertices;
		literal.GetComponent<Aster::TagComponent>(label).Tag = "##tag";
		labelDocument.Load(Aster::SceneSerializer::Serialize(literal));
		const auto& hashLabel = labelCache.Refresh(labelDocument, play);
		const auto hashVertices = frame(0, {-1000, -1000}, false, false, &hashLabel).Vertices;
		Check(hashVertices >= emptyVertices + 20);
		Aster::SceneDocument emptyDocument;
		Aster::EditorSceneSnapshot emptyCache;
		const auto& empty = emptyCache.Refresh(emptyDocument, play);
		Check(frame(0, {-1000, -1000}, false, false, &empty).Hierarchy.SubmittedRows == 0);
		rejected = false;
		try
		{
			Aster::DrawHierarchy(snapshot, selection);
		}
		catch (const std::logic_error&)
		{
			rejected = true;
		}
		Check(rejected); // Calls after Render are rejected in Release too.
		for (const auto& invalid : nlohmann::json::array(
				 {nullptr, nlohmann::json::array(), nlohmann::json::object(),
				  nlohmann::json{{"entities", nlohmann::json::object()}},
				  nlohmann::json{{"entities", std::vector<nlohmann::json>(Aster::SceneSerializer::MaxEntities + 1)}}}))
		{
			const auto beforeSelection = selection;
			ImGui::NewFrame();
			ImGui::Begin("Invalid input");
			rejected = false;
			try
			{
				Aster::DrawHierarchy({"", invalid}, selection);
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			ImGui::End();
			ImGui::Render();
			Check(rejected && selection == beforeSelection);
		}
		std::cout << "Clipped hierarchy rows, UUID selection, scrolling, disabled input and literal labels passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
