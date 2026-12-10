#pragma once

namespace Components
{
	// Create a Class soldier preview (soldier holding the weapon of the class being edited)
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

		// One weapon of a custom class, as saved in the player data
		struct Loadout
		{
			std::string weapon = "m4";
			std::string attachments[2];
			std::string camo;

			bool Has(const std::string& attachment) const
			{
				return attachments[0] == attachment || attachments[1] == attachment;
			}
		};

		struct Scene
		{
			const Game::XModel* body = nullptr;
			const Game::XModel* head = nullptr;
			const Game::XModel* gun = nullptr;
			std::vector<std::string> bodyBones;
			std::vector<std::string> headBones;
			Anim stance;
			Anim draw;
			std::vector<std::string> gunBones;
			Loadout loadout;
			bool leftHanded = false;
		};

		static Scene Current;
		static std::mutex SceneMutex;
		static std::string Problem;
		static bool WasOpen;
		static int OpenedAt;
		static int DrawnAt;
		static std::string SceneKey;
		static std::string Slot;
		static std::string LastReport;
		static int Reports;
		static bool Framed;
		static D3DXMATRIX Framing;
		static float CameraDistance;

		static void Draw();
		static void LoadScene(const Loadout& loadout);
		static Loadout ReadClass(const char* array, int index, int slot);
		static int FindClassIndex();
		static std::string FocusedItem();
		static void Report(const std::string& state);
		static void BlendPose(Pose& pose, const Pose& over, float weight);

		static void ApplyAnim(const Anim& anim, float frame, Pose& pose);
		static std::vector<D3DXMATRIX> PoseBody(const Scene& scene, const Pose& pose);
		static D3DXMATRIX Transform(const float* rotation, const float* offset);

		static void RenderModel(IDirect3DDevice9* device);
		static void RenderSoldier(IDirect3DDevice9* device);
		static int DrawSkinned(IDirect3DDevice9* device, const Game::XModel* model, const std::vector<D3DXMATRIX>& bones, D3DXVECTOR3* mins, D3DXVECTOR3* maxs);
	};
}
