#include "Aster/Editor/ViewportTools.h"
#include <algorithm>
#include <cmath>
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		template <typename Value>
		void FiniteVector(const Value& value)
		{
			for (int axis = 0; axis < value.length(); ++axis)
				if (!std::isfinite(value[axis]))
					throw std::invalid_argument("Viewport guides require finite coordinates");
		}
		void Validate(const glm::mat4& matrix, glm::vec2 position, glm::vec2 size)
		{
			for (int column = 0; column < 4; ++column)
				FiniteVector(matrix[column]);
			FiniteVector(position);
			FiniteVector(size);
			FiniteVector(position + size);
			if (size.x <= 0 || size.y <= 0)
				throw std::invalid_argument("Viewport guide dimensions must be positive");
		}
		constexpr std::array<ImU32, 3> Colors{IM_COL32(235, 100, 105, 230), IM_COL32(110, 210, 145, 230),
											  IM_COL32(100, 165, 245, 230)};
	}
	std::optional<std::array<glm::vec2, 2>> ProjectGuideSegment(const glm::mat4& viewProjection, glm::vec3 start,
																glm::vec3 end, glm::vec2 position, glm::vec2 size)
	{
		Validate(viewProjection, position, size);
		FiniteVector(start);
		FiniteVector(end);
		glm::dvec4 first = glm::dmat4(viewProjection) * glm::dvec4(start, 1);
		glm::dvec4 last = glm::dmat4(viewProjection) * glm::dvec4(end, 1);
		// The extra w plane prevents zero/negative division at the camera plane.
		for (const auto plane : std::array<glm::dvec4, 7>{
				 {{1, 0, 0, 1}, {-1, 0, 0, 1}, {0, 1, 0, 1}, {0, -1, 0, 1}, {0, 0, 1, 0}, {0, 0, -1, 1}, {0, 0, 0, 1}}})
		{
			const double offset = plane == glm::dvec4(0, 0, 0, 1) ? 1e-6 : 0;
			const double near = glm::dot(plane, first) - offset, far = glm::dot(plane, last) - offset;
			if (near < 0 && far < 0)
				return {};
			if (near < 0 || far < 0)
			{
				const auto clipped = first + (last - first) * (near / (near - far));
				if (near < 0)
					first = clipped;
				else
					last = clipped;
			}
		}
		std::array<glm::vec2, 2> result;
		for (size_t index = 0; index < result.size(); ++index)
		{
			const auto point = index == 0 ? first : last;
			const auto normalized = glm::clamp(glm::dvec2(point) / point.w, glm::dvec2(-1), glm::dvec2(1));
			result[index] = position + glm::vec2(normalized * 0.5 + 0.5) * size;
		}
		return result;
	}
	ViewportGuideResult DrawViewportGuides(const glm::mat4& view, const glm::mat4& projection, glm::vec3 focus,
										   float distance, glm::vec2 position, glm::vec2 size,
										   const ViewportGuides& guides, bool editorView)
	{
		if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
			throw std::logic_error("Viewport guides require an active ImGui frame");
		Validate(view, position, size);
		Validate(projection, position, size);
		FiniteVector(focus);
		if (!std::isfinite(distance) || distance < 0.01f || distance > 1e8f ||
			glm::any(glm::greaterThan(glm::abs(focus), glm::vec3(1e8f))))
			throw std::invalid_argument("Viewport guides exceed editor camera range");
		ViewportGuideResult result;
		if (!editorView)
			return result;
		const auto camera = projection * view;
		Validate(camera, position, size);
		auto* draw = ImGui::GetWindowDrawList();
		draw->PushClipRect({position.x, position.y}, {position.x + size.x, position.y + size.y}, true);
		const float spacing = std::pow(10.0f, std::floor(std::log10(distance / 10)));
		auto line = [&](glm::vec3 start, glm::vec3 end, ImU32 color, float width = 1.0f)
		{
			const auto projected = ProjectGuideSegment(camera, start, end, position, size);
			if (!projected)
				return false;
			draw->AddLine({(*projected)[0].x, (*projected)[0].y}, {(*projected)[1].x, (*projected)[1].y}, color, width);
			return true;
		};
		const float gridFade = std::clamp((std::abs(view[1].z) - 0.02f) / 0.2f, 0.0f, 1.0f);
		if (guides.Grid && gridFade > 0)
		{
			const glm::vec3 center{std::floor(focus.x / spacing) * spacing, 0, std::floor(focus.z / spacing) * spacing};
			const float extent = spacing * 20;
			for (int index = -20; index <= 20; ++index)
			{
				const float offset = static_cast<float>(index) * spacing;
				const int alpha = static_cast<int>((index % 5 == 0 ? 85.0f : 40.0f) * gridFade);
				const auto color = IM_COL32(145, 165, 195, alpha);
				result.GridSegments +=
					line(center + glm::vec3(offset, 0, -extent), center + glm::vec3(offset, 0, extent), color);
				result.GridSegments +=
					line(center + glm::vec3(-extent, 0, offset), center + glm::vec3(extent, 0, offset), color);
			}
		}
		if (guides.Origin)
		{
			for (int axis = 0; axis < 3; ++axis)
			{
				glm::vec3 end(0);
				end[axis] = spacing * 2;
				(void)line(glm::vec3(0), end, Colors[static_cast<size_t>(axis)], 1.5f);
			}
			if (const auto point = ProjectGuideSegment(camera, glm::vec3(0), glm::vec3(0), position, size))
			{
				const ImVec2 origin{(*point)[0].x, (*point)[0].y};
				draw->AddCircle(origin, 4, IM_COL32(225, 230, 240, 225));
				draw->AddText({origin.x + 6, origin.y + 4}, IM_COL32(225, 230, 240, 225), "0");
				result.OriginVisible = true;
			}
		}
		const float scale = ImGui::GetFontSize() / 14;
		if (guides.Orientation && size.x >= 110 * scale && size.y >= 110 * scale)
		{
			const ImVec2 center{position.x + size.x - 53 * scale, position.y + 53 * scale};
			draw->AddCircleFilled(center, 43 * scale, IM_COL32(20, 24, 31, 175));
			std::array<int, 3> order{0, 1, 2};
			std::sort(order.begin(), order.end(), [&](int a, int b) { return view[a].z < view[b].z; });
			for (const int axis : order)
			{
				const ImVec2 end{center.x + std::clamp(view[axis].x, -1.0f, 1.0f) * 28 * scale,
								 center.y - std::clamp(view[axis].y, -1.0f, 1.0f) * 28 * scale};
				draw->AddLine(center, end, Colors[static_cast<size_t>(axis)], 2 * scale);
				draw->AddCircleFilled(end, 9 * scale, IM_COL32(30, 36, 45, 255));
				const char label[]{static_cast<char>('X' + axis), '\0'};
				const auto text = ImGui::CalcTextSize(label);
				draw->AddText({end.x - text.x / 2, end.y - text.y / 2}, Colors[static_cast<size_t>(axis)], label);
			}
			result.OrientationDrawn = true;
		}
		draw->PopClipRect();
		return result;
	}
}
