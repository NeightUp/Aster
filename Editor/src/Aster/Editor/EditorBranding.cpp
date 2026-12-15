#include "Aster/Editor/EditorBranding.h"
#include "AsterBranding.generated.h"
#include <array>
#include <cmath>
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	EditorIcon GetEditorIcon()
	{
		return {Branding::IconSize, Branding::IconPixels};
	}
	void DrawEditorWordmark(float height)
	{
		if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
			throw std::logic_error("Editor wordmark requires an active ImGui frame");
		if (!std::isfinite(height) || height < 0 || height > 256)
			throw std::invalid_argument("Editor wordmark height must be in [0,256]");
		if (height == 0)
			height = ImGui::GetFrameHeight();
		const auto position = ImGui::GetCursorScreenPos();
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddRectFilled(position, {position.x + height, position.y + height}, Branding::Background,
							height * Branding::Radius / 128);
		for (const auto& shape : Branding::Shapes)
		{
			std::array<ImVec2, Branding::MaxPoints> points;
			for (size_t index = 0; index < shape.Points.size(); ++index)
				points[index] = {position.x + shape.Points[index].X * height / 128,
								 position.y + shape.Points[index].Y * height / 128};
			draw->AddConcavePolyFilled(points.data(), static_cast<int>(shape.Points.size()), shape.Color);
		}
		const auto text = ImGui::CalcTextSize("ASTER");
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		draw->AddText({position.x + height + gap, position.y + (height - text.y) / 2}, IM_COL32(112, 174, 232, 255),
					  "ASTER");
		ImGui::Dummy({height + gap + text.x, height});
	}
}
