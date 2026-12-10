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

		for (auto i = 0; i < count; ++i)
		{
			const auto* menu = context->menuStack[i];
			if (!menu || !menu->window.name)
			{
				continue;
			}

			const std::string name = menu->window.name;
			if (name.find("cac") != std::string::npos)
			{
				isClassMenu = true;
			}
		}

		const auto width = static_cast<float>(Renderer::Width());
		const auto height = static_cast<float>(Renderer::Height());

		if (!isClassMenu)
		{
			return;
		}

		auto* font = Game::R_RegisterFont("fonts/smallFont", 0);
		if (!font)
		{
			return;
		}

		float textColor[4] = { 1.0f, 1.0f, 0.0f, 1.0f };

		// Marker where the soldier will stand
		float boxColor[4] = { 0.1f, 0.8f, 0.2f, 0.35f };
		const auto x = width * 0.02f;
		const auto y = height * 0.18f;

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
