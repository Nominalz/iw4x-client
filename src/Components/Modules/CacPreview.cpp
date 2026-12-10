#include "CacPreview.hpp"

namespace Components
{
	void CacPreview::Draw()
	{
		const auto* context = Game::uiContext;
		const auto count = std::min<int>(context->openMenuCount, static_cast<int>(ARRAYSIZE(context->menuStack)));
		if (count <= 0)
		{
			return;
		}

		auto isClassMenu = false;
		std::string names;

		for (auto i = 0; i < count; ++i)
		{
			const auto* menu = context->menuStack[i];
			if (!menu || !menu->window.name)
			{
				continue;
			}

			const std::string name = menu->window.name;
			names.append(name).append("  ");

			if (name.find("cac") != std::string::npos || name.find("class") != std::string::npos)
			{
				isClassMenu = true;
			}
		}

		auto* font = Game::R_RegisterFont("fonts/smallFont", 0);
		if (!font)
		{
			return;
		}

		const auto width = static_cast<float>(Renderer::Width());
		const auto height = static_cast<float>(Renderer::Height());
		float textColor[4] = { 1.0f, 1.0f, 0.0f, 1.0f };

		// Temporary: list the open menus so the right one can be identified
		Game::R_AddCmdDrawText(names.data(), std::numeric_limits<int>::max(), font, 10.0f, 20.0f, 1.0f, 1.0f, 0.0f, textColor, Game::ITEM_TEXTSTYLE_SHADOWED);

		if (!isClassMenu)
		{
			return;
		}

		// Marker where the soldier will stand
		float boxColor[4] = { 0.1f, 0.8f, 0.2f, 0.35f };
		const auto x = width * 0.72f;
		const auto y = height * 0.15f;

		Game::CL_DrawStretchPicPhysical(x, y, width * 0.22f, height * 0.7f, 0.0f, 0.0f, 1.0f, 1.0f, boxColor, Game::sharedUiInfo->assets.whiteMaterial);
		Game::R_AddCmdDrawText("SOLDIER HERE", std::numeric_limits<int>::max(), font, x + 10.0f, y + 25.0f, 1.0f, 1.0f, 0.0f, textColor, Game::ITEM_TEXTSTYLE_SHADOWED);
	}

	CacPreview::CacPreview()
	{
		if (Dedicated::IsEnabled() || ZoneBuilder::IsEnabled())
		{
			return;
		}

		Scheduler::Loop(Draw, Scheduler::Pipeline::RENDERER);
	}
}
