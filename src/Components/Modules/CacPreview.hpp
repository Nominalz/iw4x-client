#pragma once

namespace Components
{
	// Create a Class soldier preview (stage 0: prove we can detect the menu and draw on it)
	class CacPreview : public Component
	{
	public:
		CacPreview();

	private:
		static void Draw();
	};
}
