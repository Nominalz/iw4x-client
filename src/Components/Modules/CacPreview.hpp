#pragma once

namespace Components
{
	// Create a Class soldier preview (stage 2: still soldier with head and a gun)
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

		// A model and where it sits relative to the body
		struct Part
		{
			const Game::XModel* model;
			D3DXMATRIX attach;
		};

		static std::vector<Part> Parts;
		static std::mutex PartsMutex;
		static std::atomic<int> SurfacesDrawn;
		static std::string Status;
		static bool WasOpen;

		static void Draw();
		static void PickModels();
		static void DumpModel(std::ofstream& out, const Game::XModel* model);
		static void DumpAnim(std::ofstream& out, const Game::XAnimParts* anim);
		static int FindBone(const Game::XModel* model, const std::string& name);
		static D3DXMATRIX BoneMatrix(const Game::XModel* model, int bone);
		static bool Attach(const Game::XModel* body, const Game::XModel* child, const std::string& tag, std::vector<Part>& parts);
		static void RenderModel(IDirect3DDevice9* device);
		static D3DXMATRIX Framing;
		static void SetCamera(IDirect3DDevice9* device);
		static int DrawSurfaces(IDirect3DDevice9* device, const Part& part);
	};
}
