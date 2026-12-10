#pragma once

namespace Components
{
	// Create a Class soldier preview (stage 1: one still body model drawn on the menu)
	class CacPreview : public Component
	{
	public:
		CacPreview();

	private:
		struct Vertex
		{
			float x, y, z;
			D3DCOLOR color;
			float u, v;
		};

		static std::atomic<Game::XModel*> Model;
		static std::atomic<int> SurfacesDrawn;
		static std::string Status;
		static bool WasOpen;

		static void Draw();
		static void PickModel();
		static void RenderModel(IDirect3DDevice9* device);
		static void DrawSurfaces(IDirect3DDevice9* device, const Game::XModel* model);
	};
}
