#pragma once

namespace Components
{
	// Create a Class soldier preview (stage 3: posed soldier with idle and weapon draw animations)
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

		struct Anim
		{
			const Game::XAnimParts* data = nullptr;
			std::vector<std::string> names;
		};

		// What one animation says about one bone
		struct BonePose
		{
			D3DXQUATERNION rotation;
			D3DXVECTOR3 offset;
			bool hasRotation = false;
			bool hasOffset = false;
		};

		using Pose = std::unordered_map<std::string, BonePose>;

		struct Scene
		{
			const Game::XModel* body = nullptr;
			const Game::XModel* head = nullptr;
			const Game::XModel* gun = nullptr;
			std::vector<std::string> bodyBones;
			std::vector<std::string> headBones;
			Anim stance;
			Anim draw;
		};

		static Scene Current;
		static std::mutex SceneMutex;
		static std::string Problem;
		static bool WasOpen;
		static int OpenedAt;
		static bool Framed;
		static D3DXMATRIX Framing;
		static float CameraDistance;

		static void Draw();
		static void LoadScene();

		static void ApplyAnim(const Anim& anim, float frame, Pose& pose);
		static std::vector<D3DXMATRIX> PoseBody(const Scene& scene, const Pose& pose);
		static D3DXMATRIX Transform(const float* rotation, const float* offset);

		static void RenderModel(IDirect3DDevice9* device);
		static void RenderSoldier(IDirect3DDevice9* device);
		static int DrawSkinned(IDirect3DDevice9* device, const Game::XModel* model, const std::vector<D3DXMATRIX>& bones, D3DXVECTOR3* mins, D3DXVECTOR3* maxs);
	};
}
