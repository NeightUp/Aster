#include "Aster/Editor/AgentController.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportJob.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/ProjectAssets.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Aster
{
	namespace
	{
		using Json = nlohmann::json;
		struct CommandError : std::runtime_error
		{
			std::string Code;
			CommandError(std::string code, const std::string& message)
				: std::runtime_error(message), Code(std::move(code))
			{
			}
		};
		void Fields(const Json& parameters, std::initializer_list<std::string_view> required,
					std::initializer_list<std::string_view> optional = {})
		{
			for (auto field : required)
				if (!parameters.contains(field))
					throw CommandError("invalid_params", "Missing parameter: " + std::string(field));
			for (const auto& [key, value] : parameters.items())
			{
				(void)value;
				if (std::find(required.begin(), required.end(), key) == required.end() &&
					std::find(optional.begin(), optional.end(), key) == optional.end())
					throw CommandError("invalid_params", "Unknown parameter: " + key);
			}
		}
		InputState ParseInput(const Json& value)
		{
			if (!value.is_object())
				throw CommandError("invalid_params", "Input must be an object");
			Fields(value, {}, {"heldKeys", "heldMouse", "keys", "mouse", "cursor", "scroll", "focused"});
			InputState input;
			auto held = [&](const char* field, size_t limit, const auto& set)
			{
				if (!value.contains(field))
					return;
				const auto& names = value.at(field);
				if (!names.is_array() || names.size() > limit)
					throw CommandError("invalid_params", "Held input must be a bounded name array");
				std::set<std::string> seen;
				for (const auto& name : names)
				{
					if (!name.is_string() || name.get_ref<const std::string&>().size() > 32 ||
						!seen.insert(name.get<std::string>()).second)
						throw CommandError("invalid_params", "Held input names must be unique strings");
					set(name.get_ref<const std::string&>(), true);
				}
			};
			auto setKey = [&](std::string_view name, bool down) { input.SetKey(ParseKey(name), down); };
			auto setMouse = [&](std::string_view name, bool down)
			{ input.SetMouseButton(ParseMouseButton(name), down); };
			held("heldKeys", static_cast<size_t>(Key::Count), setKey);
			held("heldMouse", static_cast<size_t>(MouseButton::Count), setMouse);
			input.EndTick(); // Held buttons introduce no press edges.
			auto events = [&](const char* field, size_t limit, const auto& set)
			{
				if (!value.contains(field))
					return;
				const auto& entries = value.at(field);
				if (!entries.is_array() || entries.size() > limit)
					throw CommandError("invalid_params", "Input events must be a bounded array");
				for (const auto& event : entries)
				{
					if (!event.is_object())
						throw CommandError("invalid_params", "Input events must be objects");
					Fields(event, {"name", "down"});
					if (!event.at("name").is_string() || event.at("name").get_ref<const std::string&>().size() > 32 ||
						!event.at("down").is_boolean())
						throw CommandError("invalid_params", "Input events require a name and boolean down");
					set(event.at("name").get_ref<const std::string&>(), event.at("down").get<bool>());
				}
			};
			events("keys", 128, setKey);
			events("mouse", 32, setMouse);
			auto vector = [&](const char* field)
			{
				const auto& coordinates = value.at(field);
				if (!coordinates.is_array() || coordinates.size() != 2 || !coordinates[0].is_number() ||
					!coordinates[1].is_number())
					throw CommandError("invalid_params", "Input coordinates must contain two numbers");
				return glm::dvec2(coordinates[0].get<double>(), coordinates[1].get<double>());
			};
			if (value.contains("cursor"))
				input.SetCursorPosition(vector("cursor"));
			if (value.contains("scroll"))
			{
				const auto scroll = vector("scroll");
				if (!std::isfinite(scroll.x) || !std::isfinite(scroll.y) || std::abs(scroll.x) > 10000 ||
					std::abs(scroll.y) > 10000)
					throw CommandError("invalid_params", "Scroll must be finite and within +/-10000");
				input.AddScroll(scroll);
			}
			if (value.contains("focused"))
			{
				if (!value.at("focused").is_boolean())
					throw CommandError("invalid_params", "Input focused must be boolean");
				input.SetFocused(value.at("focused").get<bool>());
			}
			return input;
		}
	}

	std::string AgentController::Execute(std::string_view input)
	{
		Json id = nullptr;
		bool envelopeValid = false;
		auto error = [&](std::string_view code, std::string_view message)
		{
			return Json{{"version", 1}, {"id", id}, {"ok", false}, {"error", {{"code", code}, {"message", message}}}}
				.dump(-1, ' ', false, Json::error_handler_t::replace);
		};
		try
		{
			const auto request = Detail::ParseJsonDocument(input, SceneSerializer::MaxDocumentBytes);
			if (request.is_object() && request.contains("id") && request["id"].is_string() &&
				request["id"].get_ref<const std::string&>().size() <= 128)
				id = request["id"];
			if (!request.is_object() || request.size() != 4 || id.is_null() || id == "" ||
				!request.contains("version") || !request["version"].is_number_integer() || request["version"] != 1 ||
				!request.contains("method") || !request["method"].is_string() ||
				request["method"].get_ref<const std::string&>().size() > 64 || !request.contains("params") ||
				!request["params"].is_object())
				throw CommandError("invalid_request", "Expected version, string id/method and object params");
			envelopeValid = true;
			const auto method = request["method"].get<std::string>();
			const auto& parameters = request["params"];
			auto& document = m_Project.GetDocument();
			auto playing = [&] { return m_Actions.IsPlaying && m_Actions.IsPlaying(); };
			auto exporting = [&] { return m_ExportJob && m_ExportJob->GetStatus().State == ExportJobState::Running; };
			auto busy = [&] { return document.IsTransactionActive() || playing() || exporting(); };
			auto exportStatus = [&]
			{
				const auto job = m_ExportJob->GetStatus();
				const char* state = job.State == ExportJobState::Idle		 ? "idle"
									: job.State == ExportJobState::Running	 ? "running"
									: job.State == ExportJobState::Succeeded ? "succeeded"
									: job.State == ExportJobState::Cancelled ? "cancelled"
																			 : "failed";
				return Json{{"format", "aster.export.job"},
							{"version", 1},
							{"jobID", job.ID},
							{"state", state},
							{"output", PathToUTF8(job.Output)},
							{"message", job.Message},
							{"revision", document.GetRevision().ToString()}};
			};
			auto status = [&]
			{
				Json project = nullptr;
				if (m_Project.IsOpen())
					project = {{"name", m_Project.GetName()},
							   {"file", PathToUTF8(m_Project.GetProjectFile())},
							   {"root", PathToUTF8(m_Project.GetRoot())},
							   {"startScene", m_Project.GetScenePath()}};
				Json methods = Json::array({"editor.status", "scene.get", "scene.apply", "scene.undo", "scene.redo",
											"editor.select", "project.open", "project.create", "project.save",
											"export.plan", "assets.list", "prefab.instantiate", "entity.duplicate"});
				if (m_Actions.FrameViewport)
					methods.push_back("viewport.frame");
				if (m_Actions.CaptureViewport)
					methods.push_back("viewport.capture");
				if (m_Actions.NavigateViewport)
					methods.push_back("viewport.navigate");
				if (m_Actions.StepPlayInput)
					methods.push_back("play.input_step");
				if (m_Actions.ViewportCameraAction)
				{
					methods.push_back("viewport.status");
					methods.push_back("viewport.camera");
				}
				if (m_Actions.ReloadAssets)
					methods.push_back("assets.reload");
				if (m_Actions.CloseEditor)
					methods.push_back("editor.close");
				if (m_ExportJob)
					for (const char* name : {"export.status", "export.start", "export.cancel"})
						methods.push_back(name);
				if (m_Actions.PlayAction)
					for (const char* name : {"play.status", "play.get", "play.start", "play.pause", "play.resume",
											 "play.step", "play.stop"})
						methods.push_back(name);
				Json selected = nullptr;
				if (!m_Selection.empty() &&
					document.GetScene().IsAlive(document.GetScene().FindEntity(UUID::Parse(m_Selection))))
					selected = m_Selection;
				return Json{{"revision", document.GetRevision().ToString()},
							{"busy", busy()},
							{"modified", m_Project.IsModified()},
							{"canUndo", document.CanUndo()},
							{"canRedo", document.CanRedo()},
							{"selection", selected},
							{"project", project},
							{"methods", methods}};
			};
			auto ready = [&](bool allowPlay = false, bool allowExport = false)
			{
				if (document.IsTransactionActive() || (!allowPlay && playing()) || (!allowExport && exporting()))
					throw CommandError("busy", "A GUI gesture, play session or export is in progress");
				if (!parameters["expectedRevision"].is_string())
					throw CommandError("invalid_params", "expectedRevision must be a UUID string");
				if (UUID::Parse(parameters["expectedRevision"].get<std::string>()) != document.GetRevision())
					throw CommandError("stale_revision", "Read the current scene before editing");
			};
			Json result;
			if (method == "editor.status")
			{
				Fields(parameters, {});
				result = status();
			}
			else if (method == "assets.list")
			{
				Fields(parameters, {}, {"directory"});
				const auto listing = ListProjectAssets(m_Project, parameters.value("directory", std::string{}));
				auto entries = Json::array();
				for (const auto& entry : listing.Entries)
					entries.push_back({{"path", entry.Path}, {"directory", entry.Directory}, {"bytes", entry.Bytes}});
				result = {{"directory", listing.Directory},
						  {"entries", std::move(entries)},
						  {"skipped", listing.Skipped},
						  {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "scene.get")
			{
				Fields(parameters, {});
				result = {{"scene", Json::parse(document.Save())},
						  {"revision", document.GetRevision().ToString()},
						  {"busy", busy()}};
			}
			else if (method == "scene.apply")
			{
				Fields(parameters, {"expectedRevision", "commands"});
				ready();
				if (!parameters["commands"].is_object())
					throw CommandError("invalid_params", "commands must be an aster.commands object");
				const bool changed = document.Apply(parameters["commands"].dump());
				result = {{"changed", changed}, {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "scene.undo" || method == "scene.redo")
			{
				Fields(parameters, {"expectedRevision"});
				ready();
				const bool changed = method == "scene.undo" ? document.Undo() : document.Redo();
				result = {{"changed", changed}, {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "entity.duplicate")
			{
				Fields(parameters, {"expectedRevision", "entity"});
				ready();
				const auto entityID = UUID::Parse(parameters.at("entity").get<std::string>());
				if (!document.GetScene().IsAlive(document.GetScene().FindEntity(entityID)))
					throw CommandError("not_found", "Entity is not in the active scene");
				const auto created = document.DuplicateEntity(entityID);
				m_Selection = created.ToString();
				result = {{"entity", m_Selection}, {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "editor.select")
			{
				Fields(parameters, {"expectedRevision", "entity"});
				ready();
				if (parameters["entity"].is_null())
					m_Selection.clear();
				else
				{
					const auto entityID = UUID::Parse(parameters["entity"].get<std::string>());
					if (!document.GetScene().IsAlive(document.GetScene().FindEntity(entityID)))
						throw CommandError("not_found", "Entity is not in the active scene");
					m_Selection = entityID.ToString();
				}
				result = status();
			}
			else if (method == "project.open" || method == "project.create")
			{
				if (method == "project.create")
					Fields(parameters, {"expectedRevision", "path", "name"}, {"discardChanges"});
				else
					Fields(parameters, {"expectedRevision", "path"}, {"discardChanges"});
				ready();
				const bool discard = parameters.value("discardChanges", false);
				if (m_Project.IsModified() && !discard)
					throw CommandError("unsaved_changes", "Set discardChanges explicitly to replace a modified scene");
				const auto path = parameters["path"].get<std::string>();
				if (path.empty() || path.size() > 4096 || path.find('\0') != std::string::npos)
					throw CommandError("invalid_params", "Invalid project path");
				if (method == "project.create")
					m_Project.Create(PathFromUTF8(path), parameters["name"].get<std::string>(), discard);
				else
					m_Project.Open(PathFromUTF8(path));
				m_Selection.clear();
				result = status();
			}
			else if (method == "editor.close")
			{
				Fields(parameters, {"expectedRevision"}, {"discardChanges"});
				ready();
				const bool discard = parameters.value("discardChanges", false);
				if (m_Project.IsModified() && !discard)
					throw CommandError("unsaved_changes", "Save or explicitly discard changes before closing");
				if (!m_Actions.CloseEditor)
					throw CommandError("unavailable", "Editor shutdown is unavailable");
				m_Actions.CloseEditor();
				result = {{"closing", true}};
			}
			else if (method == "export.status" || method == "export.start" || method == "export.cancel")
			{
				if (method == "export.status")
					Fields(parameters, {});
				else if (method == "export.start")
				{
					Fields(parameters, {"expectedRevision", "recipePath", "outputPath"},
						   {"bundleIdentifier", "bundleVersion"});
					ready();
				}
				else
				{
					Fields(parameters, {"expectedRevision", "expectedJobID"});
					ready(false, true);
				}
				if (!m_ExportJob)
					throw CommandError("unavailable", "Export tools are unavailable");
				if (method == "export.start")
				{
					if (m_Project.IsModified())
						throw CommandError("unsaved_changes", "Save the scene before exporting");
					auto path = [&](const char* field)
					{
						const auto text = parameters[field].get<std::string>();
						if (text.empty() || text.size() > 4096 || text.find('\0') != std::string::npos)
							throw CommandError("invalid_params", "Invalid export path");
						return PathFromUTF8(text);
					};
					ExportOptions options;
					if (parameters.contains("bundleIdentifier"))
						options.BundleIdentifier = parameters["bundleIdentifier"].get<std::string>();
					if (parameters.contains("bundleVersion"))
						options.BundleVersion = parameters["bundleVersion"].get<std::string>();
					m_ExportJob->Start(m_Project, path("recipePath"), path("outputPath"), options);
				}
				else if (method == "export.cancel")
				{
					const auto expected = UUID::Parse(parameters["expectedJobID"].get<std::string>()).ToString();
					if (expected != m_ExportJob->GetStatus().ID)
						throw CommandError("stale_export_job", "Read export.status before cancelling");
					m_ExportJob->Cancel(expected);
				}
				result = exportStatus();
			}
			else if (method == "export.plan")
			{
				Fields(parameters, {"recipe"});
				if (!parameters["recipe"].is_object())
					throw CommandError("invalid_params", "recipe must be an aster.export object");
				if (busy())
					throw CommandError("busy", "Stop play and finish GUI gestures before export planning");
				if (m_Project.IsModified())
					throw CommandError("unsaved_changes", "Save the scene before export planning");
				const auto plan = BuildExportPlan(m_Project, parameters["recipe"].dump());
				result = {{"format", "aster.export.plan"},
						  {"version", 1},
						  {"name", plan.Name},
						  {"startScene", plan.StartScene},
						  {"files", plan.Files},
						  {"scenes", plan.Scenes},
						  {"payloadBytes", plan.PayloadBytes},
						  {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "prefab.instantiate")
			{
				Fields(parameters, {"expectedRevision", "asset"}, {"offset"});
				ready();
				if (!parameters.at("asset").is_string())
					throw CommandError("invalid_params", "Prefab asset must be a project-relative path");
				glm::vec3 offset(0);
				if (parameters.contains("offset"))
				{
					const auto& position = parameters.at("offset");
					if (!position.is_array() || position.size() != 3)
						throw CommandError("invalid_params", "Prefab offset must contain three numbers");
					for (size_t channel = 0; channel < 3; ++channel)
					{
						if (!position[channel].is_number())
							throw CommandError("invalid_params", "Prefab offset must contain three numbers");
						offset[static_cast<int>(channel)] = position[channel].get<float>();
					}
				}
				const auto created =
					m_Project.InstantiatePrefab(parameters.at("asset").get_ref<const std::string&>(), offset);
				auto ids = Json::array();
				for (auto entityID : created)
					ids.push_back(entityID.ToString());
				if (!created.empty())
					m_Selection = created.front().ToString();
				result = {{"entities", std::move(ids)}, {"revision", document.GetRevision().ToString()}};
			}
			else if (method == "project.save")
			{
				Fields(parameters, {"expectedRevision"});
				ready();
				m_Project.SaveScene();
				result = status();
			}
			else if (method == "viewport.capture")
			{
				Fields(parameters, {}, {"maxEdge"});
				uint32_t maxEdge = 1024;
				if (parameters.contains("maxEdge"))
				{
					const auto& edge = parameters.at("maxEdge");
					if (!edge.is_number_integer() || edge < 1 || edge > 1024)
						throw CommandError("invalid_params", "Capture maxEdge must be an integer in [1,1024]");
					maxEdge = edge.get<uint32_t>();
				}
				if (!m_Actions.CaptureViewport)
					throw CommandError("unavailable", "Viewport capture is unavailable");
				result = Json::parse(m_Actions.CaptureViewport(maxEdge));
				result["revision"] = document.GetRevision().ToString();
			}
			else if (method == "viewport.navigate")
			{
				Fields(parameters, {"expectedRevision"}, {"orbit", "pan", "zoom"});
				ready(true);
				auto number = [](const Json& value, double limit)
				{
					if (!value.is_number())
						throw CommandError("invalid_params", "Navigation deltas must be numbers");
					const auto delta = value.get<double>();
					if (!std::isfinite(delta) || std::abs(delta) > limit)
						throw CommandError("invalid_params", "Navigation delta exceeds its finite range");
					return static_cast<float>(delta);
				};
				auto vector = [&](const char* name)
				{
					if (!parameters.contains(name))
						return glm::vec2(0);
					const auto& value = parameters.at(name);
					if (!value.is_array() || value.size() != 2)
						throw CommandError("invalid_params", "Orbit and pan require two numbers");
					return glm::vec2(number(value[0], 10000), number(value[1], 10000));
				};
				const auto orbit = vector("orbit"), pan = vector("pan");
				const float zoom = parameters.contains("zoom") ? number(parameters.at("zoom"), 10) : 0;
				if (!m_Actions.NavigateViewport)
					throw CommandError("unavailable", "Viewport navigation is unavailable");
				result = Json::parse(m_Actions.NavigateViewport(orbit, pan, zoom));
				result["revision"] = document.GetRevision().ToString();
			}
			else if (method == "viewport.status" || method == "viewport.camera")
			{
				std::string action = "status";
				if (method == "viewport.status")
					Fields(parameters, {});
				else
				{
					Fields(parameters, {"expectedRevision", "mode"});
					ready(true);
					if (!parameters["mode"].is_string() ||
						(parameters["mode"] != "editor" && parameters["mode"] != "scene"))
						throw CommandError("invalid_params", "Viewport mode must be editor or scene");
					action = parameters["mode"].get<std::string>();
				}
				if (!m_Actions.ViewportCameraAction)
					throw CommandError("unavailable", "Viewport camera control is unavailable");
				result = Json::parse(m_Actions.ViewportCameraAction(action));
				result["revision"] = document.GetRevision().ToString();
			}
			else if (method == "viewport.frame" || method == "assets.reload")
			{
				Fields(parameters, {"expectedRevision"});
				ready();
				const auto& action = method == "viewport.frame" ? m_Actions.FrameViewport : m_Actions.ReloadAssets;
				if (!action)
					throw CommandError("unavailable", "This editor action is unavailable");
				action();
				result = status();
			}
			else if (method == "play.input_step")
			{
				Fields(parameters, {"expectedRevision", "expectedPlayRevision", "input"});
				ready(true);
				if (!m_Actions.StepPlayInput)
					throw CommandError("unavailable", "Gameplay input steps are unavailable");
				if (!parameters["expectedPlayRevision"].is_string())
					throw CommandError("invalid_params", "expectedPlayRevision must be a UUID string");
				const auto current = Json::parse(m_Actions.PlayAction("status"));
				if (UUID::Parse(parameters["expectedPlayRevision"].get<std::string>()) !=
					UUID::Parse(current.at("playRevision").get<std::string>()))
					throw CommandError("stale_play_revision", "Read play status before stepping input");
				if (current.at("state") != "paused")
					throw CommandError("busy", "Gameplay input steps require paused play");
				const auto snapshot = ParseInput(parameters.at("input"));
				result = Json::parse(m_Actions.StepPlayInput(snapshot));
			}
			else if (method == "play.status" || method == "play.get" || method == "play.start" ||
					 method == "play.pause" || method == "play.resume" || method == "play.step" ||
					 method == "play.stop")
			{
				if (method == "play.status" || method == "play.get")
					Fields(parameters, {});
				else
				{
					if (method == "play.start")
					{
						Fields(parameters, {"expectedRevision", "expectedPlayRevision"}, {"audible"});
						if (parameters.contains("audible") && !parameters.at("audible").is_boolean())
							throw CommandError("invalid_params", "Audible play must be boolean");
					}
					else
						Fields(parameters, {"expectedRevision", "expectedPlayRevision"});
					ready(true);
					if (!m_Actions.PlayAction)
						throw CommandError("unavailable", "Play controls are unavailable");
					if (!parameters["expectedPlayRevision"].is_string())
						throw CommandError("invalid_params", "expectedPlayRevision must be a UUID string");
					const auto current = Json::parse(m_Actions.PlayAction("status"));
					if (UUID::Parse(parameters["expectedPlayRevision"].get<std::string>()) !=
						UUID::Parse(current.at("playRevision").get<std::string>()))
						throw CommandError("stale_play_revision", "Read the current play status before controlling it");
				}
				if (!m_Actions.PlayAction)
					throw CommandError("unavailable", "Play controls are unavailable");
				if (method == "play.start" && m_Actions.StartPlayWithAudio)
					result = Json::parse(m_Actions.StartPlayWithAudio(parameters.value("audible", false)));
				else
				{
					if (method == "play.start" && parameters.value("audible", false))
						throw CommandError("unavailable", "Audible play preview is unavailable");
					result = Json::parse(m_Actions.PlayAction(std::string_view(method).substr(5)));
				}
			}
			else
				throw CommandError("unknown_method", "Unsupported editor method");
			return Json{{"version", 1}, {"id", id}, {"ok", true}, {"result", result}}.dump(
				-1, ' ', false, Json::error_handler_t::replace);
		}
		catch (const CommandError& failure)
		{
			return error(failure.Code, failure.what());
		}
		catch (const Json::exception& failure)
		{
			return error(envelopeValid ? "invalid_params" : "invalid_request", failure.what());
		}
		catch (const std::invalid_argument& failure)
		{
			return error(envelopeValid ? "invalid_params" : "invalid_request", failure.what());
		}
		catch (const std::exception& failure)
		{
			return error("operation_failed", failure.what());
		}
	}
}
