#include "CacPreview.hpp"

namespace Components
{
	namespace
	{
		// Part of the screen the soldier stands in (fractions of the screen size)
		constexpr auto BOX_X = 0.0f;
		constexpr auto BOX_Y = 0.18f;
		constexpr auto BOX_W = 0.31f;
		constexpr auto BOX_H = 0.70f;

		// How far the soldier is turned towards the menu, and the camera's field of view (radians)
		constexpr auto TURN = 0.6f;
		constexpr auto FOV = 0.35f;
	}

	namespace
	{
		// The game's saved player data (found in LiveStorage_GetStat, first controller)
		constexpr auto PLAYER_DATA = 0x1AD3694;
		constexpr auto PLAYER_DATA_SIZE = 0x1FFCu;

		struct WeaponModel
		{
			const char* weapon;
			const char* model;
			const char* camoBase; // prefix of the camouflaged versions
		};

		constexpr WeaponModel WEAPONS[] =
		{
			{ "m4", "weapon_m4" }, { "famas", "weapon_famas", "weapon_famas_f1" }, { "scar", "weapon_scar_h" },
			{ "tavor", "weapon_tavor" }, { "fal", "weapon_fn_fal" }, { "m16", "weapon_m16" },
			{ "masada", "weapon_magpul_masada_dust", "weapon_magpul_masada" }, { "fn2000", "weapon_fn2000" },
			{ "ak47", "weapon_ak47_tactical" }, { "ak47classic", "weapon_ak47_classic" }, { "ak74u", "weapon_ak74u" },
			{ "peacekeeper", "worldmodel_bo2_peacekeeper" },
			{ "mp5k", "weapon_mp5k" }, { "ump45", "weapon_ump45" }, { "kriss", "weapon_kriss" }, { "p90", "weapon_p90" },
			{ "uzi", "weapon_mini_uzi" },
			{ "sa80", "weapon_sa80_lmg" }, { "rpd", "weapon_rpd" }, { "mg4", "weapon_mg4" },
			{ "aug", "weapon_steyr_lmg", "weapon_steyr" }, { "m240", "weapon_m240" },
			{ "barrett", "weapon_m82" }, { "wa2000", "weapon_wa2000" }, { "m21", "weapon_m14ebr_tan", "weapon_m14ebr" },
			{ "cheytac", "weapon_cheytac" }, { "dragunov", "weapon_dragunov" }, { "m40a3", "weapon_m40a3" },
			{ "usp", "weapon_usp" }, { "coltanaconda", "weapon_colt_anaconda" }, { "beretta", "weapon_beretta" },
			{ "deserteagle", "weapon_desert_eagle_tactical" }, { "deserteaglegold", "weapon_desert_eagle_gold" },
			{ "pp2000", "weapon_pp2000" }, { "glock", "weapon_glock_green" }, { "beretta393", "weapon_beretta_393" },
			{ "tmp", "weapon_mp9" },
			{ "spas12", "weapon_spas12" }, { "aa12", "weapon_aa12", "weapon_aa12_2" }, { "striker", "weapon_striker" },
			{ "ranger", "weapon_sawed_off_double_barrel" }, { "m1014", "weapon_benelli_super_90" },
			{ "model1887", "weapon_model1887" },
			{ "at4", "weapon_at4" }, { "rpg", "weapon_rpg7" }, { "stinger", "weapon_stinger" },
			{ "javelin", "weapon_javelin" }, { "m79", "weapon_m79" }, { "riotshield", "weapon_riot_shield_mp" },
		};

		bool IsOneOf(const std::string& value, std::initializer_list<const char*> options)
		{
			return std::any_of(options.begin(), options.end(), [&](const char* option) { return value == option; });
		}

		std::string Upper(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](const unsigned char c) { return static_cast<char>(std::toupper(c)); });
			return text;
		}
	}

	CacPreview::Scene CacPreview::Current;
	std::mutex CacPreview::SceneMutex;
	std::string CacPreview::Problem;
	bool CacPreview::WasOpen = false;
	int CacPreview::OpenedAt = 0;
	int CacPreview::DrawnAt = 0;
	std::string CacPreview::SceneKey;
	std::string CacPreview::Slot = "primary";
	std::string CacPreview::LastReport;
	int CacPreview::Reports = 0;
	bool CacPreview::Framed = false;
	D3DXMATRIX CacPreview::Framing;
	float CacPreview::CameraDistance = 0.0f;

	// Reads one weapon of a custom class, using the game's own description of the player data
	CacPreview::Loadout CacPreview::ReadClass(const char* array, const int index, const int slot)
	{
		Loadout loadout;
		loadout.weapon.clear();

		const auto* data = reinterpret_cast<const std::uint8_t*>(PLAYER_DATA);
		const auto* set = Game::DB_FindXAssetHeader(Game::XAssetType::ASSET_TYPE_STRUCTURED_DATA_DEF, "mp/playerdata.def").structuredDataDefSet;
		if (!set) return loadout;

		const Game::StructuredDataDef* def = nullptr;
		for (auto i = 0u; i < set->defCount; ++i)
		{
			if (set->defs[i].version == *reinterpret_cast<const int*>(data)) def = &set->defs[i];
		}
		if (!def) return loadout;

		auto type = def->rootType;
		auto offset = 0u;

		const auto member = [&](const char* name)
		{
			if (type.type != Game::DATA_STRUCT) return false;

			const auto& entry = def->structs[type.u.structIndex];
			for (auto i = 0; i < entry.propertyCount; ++i)
			{
				if (!std::strcmp(entry.properties[i].name, name))
				{
					offset += entry.properties[i].offset;
					type = entry.properties[i].type;
					return true;
				}
			}
			return false;
		};

		const auto element = [&](const int number)
		{
			if (type.type != Game::DATA_INDEXED_ARRAY) return false;

			const auto& entry = def->indexedArrays[type.u.indexedArrayIndex];
			if (number < 0 || number >= entry.arraySize) return false;

			offset += entry.elementSize * number;
			type = entry.elementType;
			return true;
		};

		const auto readEnum = [&]() -> std::string
		{
			if (type.type != Game::DATA_ENUM || offset + 2 > PLAYER_DATA_SIZE) return {};

			const auto value = *reinterpret_cast<const std::uint16_t*>(data + offset);
			const auto& entry = def->enums[type.u.enumIndex];
			for (auto i = 0; i < entry.entryCount; ++i)
			{
				if (entry.entries[i].index == value) return entry.entries[i].string;
			}
			return {};
		};

		if (!member(array) || !element(index) || !member("weaponSetups") || !element(slot)) return loadout;

		const auto setupType = type;
		const auto setupOffset = offset;
		const auto rewind = [&]
		{
			type = setupType;
			offset = setupOffset;
		};

		if (member("weapon")) loadout.weapon = readEnum();
		for (auto i = 0; i < 2; ++i)
		{
			rewind();
			if (member("attachment") && element(i)) loadout.attachments[i] = readEnum();
		}
		rewind();
		if (member("camo")) loadout.camo = readEnum();

		return loadout;
	}

	// The menus keep the number of the class being edited in one of their variables
	int CacPreview::FindClassIndex()
	{
		for (const auto& variable : Game::uiContext->localVars.table)
		{
			if (!variable.name || variable.type != Game::UILOCALVAR_INT) continue;

			const auto name = Upper(variable.name);
			if (name.find("CLASS") == std::string::npos) continue;
			if (name.find("INDEX") == std::string::npos && name.find("NUM") == std::string::npos && name.find("ID") == std::string::npos) continue;

			if (variable.u.integer >= 0 && variable.u.integer < 15) return variable.u.integer;
		}
		return 0;
	}

	std::string CacPreview::FocusedItem()
	{
		const auto* context = Game::uiContext;
		const auto count = std::min<int>(context->openMenuCount, static_cast<int>(ARRAYSIZE(context->menuStack)));

		for (auto i = count - 1; i >= 0; --i)
		{
			const auto* menu = context->menuStack[i];
			if (!menu || !menu->items || !menu->window.name || std::string(menu->window.name).find("cac") == std::string::npos) continue;

			for (auto k = 0; k < menu->itemCount; ++k)
			{
				const auto* item = menu->items[k];
				if (!item || !(item->window.dynamicFlags[0] & 2)) continue; // has focus

				return std::format("{}/{}/{}", menu->window.name, item->window.name ? item->window.name : "", item->text ? item->text : "");
			}
		}
		return {};
	}

	// Temporary: records what the menus say, so class and weapon slot detection can be checked
	void CacPreview::Report(const std::string& state)
	{
		if (state == LastReport || Reports >= 300) return;
		LastReport = state;

		std::ofstream file("cacpreview_class.txt", Reports++ ? std::ios::app : std::ios::trunc);
		file << "=== " << Reports << " ===\n" << state;
	}

	// Finds the models and animations among the loaded assets
	void CacPreview::LoadScene(const Loadout& loadout)
	{
		using Assets = std::unordered_map<std::string, void*>;
		Assets models, anims;

		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XMODEL, [](Game::XAssetHeader header, void* data)
		{
			if (header.model && header.model->name) static_cast<Assets*>(data)->emplace(header.model->name, header.model);
		}, &models, false);

		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XANIMPARTS, [](Game::XAssetHeader header, void* data)
		{
			if (header.parts && header.parts->name) static_cast<Assets*>(data)->emplace(header.parts->name, header.parts);
		}, &anims, false);

		const auto find = [](const Assets& assets, const std::string& name) -> void*
		{
			const auto entry = assets.find(name);
			return entry == assets.end() ? nullptr : entry->second;
		};

		const auto boneNames = [](const Game::XModel* model)
		{
			std::vector<std::string> names;
			for (auto i = 0; model && i < model->numBones; ++i)
			{
				const auto* name = Game::SL_ConvertToString(model->boneNames[i]);
				names.emplace_back(name ? name : "");
			}
			return names;
		};

		const auto loadAnim = [&](const std::string& name)
		{
			Anim anim;
			anim.data = static_cast<const Game::XAnimParts*>(find(anims, name));
			for (auto i = 0; anim.data && i < anim.data->boneCount[Game::PART_TYPE_ALL]; ++i)
			{
				const auto* bone = Game::SL_ConvertToString(anim.data->names[i]);
				anim.names.emplace_back(bone ? bone : "");
			}
			return anim;
		};

		Scene scene;
		scene.body = static_cast<const Game::XModel*>(find(models, "mp_body_op_sniper_ghillie_forest"));
		scene.head = static_cast<const Game::XModel*>(find(models, "head_op_sniper_ghillie_forest"));
		scene.loadout = loadout;
		for (const auto& weapon : WEAPONS)
		{
			if (loadout.weapon != weapon.weapon) continue;

			if (!loadout.camo.empty() && loadout.camo != "none")
			{
				const std::string base = weapon.camoBase ? weapon.camoBase : weapon.model;
				scene.gun = static_cast<const Game::XModel*>(find(models, base + "_" + loadout.camo));
			}
			if (!scene.gun) scene.gun = static_cast<const Game::XModel*>(find(models, weapon.model));
		}

		// Pick how he stands for this kind of weapon
		std::string stance = "pb_stand_alert";
		if (loadout.Has("akimbo")) stance = "pb_stand_alert_akimbo";
		else if (IsOneOf(loadout.weapon, { "usp", "coltanaconda", "beretta", "deserteagle", "deserteaglegold", "pp2000", "glock", "beretta393", "tmp" })) stance = "pb_stand_alert_pistol";
		else if (IsOneOf(loadout.weapon, { "at4", "rpg", "stinger", "javelin" })) stance = "pb_stand_alert_rpg";
		else if (loadout.weapon == "riotshield")
		{
			stance = "pb_stand_alert_shield";
			scene.leftHanded = true;
		}

		scene.bodyBones = boneNames(scene.body);
		scene.headBones = boneNames(scene.head);
		scene.gunBones = boneNames(scene.gun);
		scene.stance = loadAnim(stance);
		if (!scene.stance.data) scene.stance = loadAnim("pb_stand_alert");
		scene.draw = loadAnim("pt_stand_pullout_pose");

		Problem.clear();
		if (!scene.body || !scene.head || !scene.gun || !scene.stance.data || !scene.draw.data)
		{
			Problem = std::format("preview missing:{}{}{}{}{}", scene.body ? "" : " body", scene.head ? "" : " head",
				scene.gun ? "" : " gun for " + loadout.weapon, scene.stance.data ? "" : " stance", scene.draw.data ? "" : " draw");
		}

		const std::lock_guard _(SceneMutex);
		Current = std::move(scene);
	}

	// Reads one moment of an animation (the game's compressed XAnim format)
	void CacPreview::ApplyAnim(const Anim& anim, const float frame, Pose& pose)
	{
		const auto* data = anim.data;
		if (!data) return;

		const auto* dataByte = reinterpret_cast<const std::uint8_t*>(data->dataByte);
		const auto* dataShort = data->dataShort;
		const auto* dataInt = data->dataInt;
		const auto* randomByte = reinterpret_cast<const std::uint8_t*>(data->randomDataByte);
		const auto* randomShort = data->randomDataShort;
		const auto* indices = data->indices._2;

		struct Keys
		{
			int first;
			int second;
			float blend;
		};

		// Reads a key frame table and returns the two keys around the requested frame
		const auto readKeys = [&](const int size) -> Keys
		{
			const std::uint8_t* bytes = nullptr;
			const std::uint16_t* shorts = nullptr;

			if (data->numframes < 256)
			{
				bytes = dataByte;
				dataByte += size + 1;
			}
			else if (size >= 64)
			{
				dataShort += ((size - 1) >> 8) + 2;
				shorts = indices;
				indices += size + 1;
			}
			else
			{
				shorts = reinterpret_cast<const std::uint16_t*>(dataShort);
				dataShort += size + 1;
			}

			const auto at = [&](const int i) { return static_cast<float>(bytes ? bytes[i] : shorts[i]); };

			if (frame >= at(size)) return { size, size, 0.0f };

			auto i = 0;
			while (at(i + 1) <= frame) ++i;
			return { i, i + 1, std::clamp((frame - at(i)) / (at(i + 1) - at(i)), 0.0f, 1.0f) };
		};

		std::size_t bone = 0;
		const auto setRotation = [&](const float x, const float y, const float z, const float w)
		{
			D3DXQUATERNION rotation(x, y, z, w);
			D3DXQuaternionNormalize(&rotation, &rotation);

			auto& target = pose[anim.names[bone++]];
			target.rotation = rotation;
			target.hasRotation = true;
		};

		const auto* counts = data->boneCount;

		for (auto i = 0; i < counts[Game::PART_TYPE_NO_QUAT]; ++i)
		{
			setRotation(0.0f, 0.0f, 0.0f, 1.0f);
		}

		// Animated rotations: "half" ones only turn around Z
		for (const auto type : { Game::PART_TYPE_HALF_QUAT, Game::PART_TYPE_FULL_QUAT })
		{
			const auto width = type == Game::PART_TYPE_HALF_QUAT ? 2 : 4;
			for (auto i = 0; i < counts[type]; ++i)
			{
				const auto size = static_cast<std::uint16_t>(*dataShort++);
				const auto keys = readKeys(size);
				const auto* first = randomShort + keys.first * width;
				const auto* second = randomShort + keys.second * width;
				randomShort += (size + 1) * width;

				auto dot = 0.0f;
				for (auto k = 0; k < width; ++k) dot += static_cast<float>(first[k]) * static_cast<float>(second[k]);
				const auto sign = dot < 0.0f ? -1.0f : 1.0f;

				float value[4]{};
				for (auto k = 0; k < width; ++k)
				{
					value[k] = first[k] + (second[k] * sign - first[k]) * keys.blend;
				}

				if (width == 2) setRotation(0.0f, 0.0f, value[0], value[1]);
				else setRotation(value[0], value[1], value[2], value[3]);
			}
		}

		for (auto i = 0; i < counts[Game::PART_TYPE_HALF_QUAT_NO_SIZE]; ++i)
		{
			setRotation(0.0f, 0.0f, dataShort[0], dataShort[1]);
			dataShort += 2;
		}

		for (auto i = 0; i < counts[Game::PART_TYPE_FULL_QUAT_NO_SIZE]; ++i)
		{
			setRotation(dataShort[0], dataShort[1], dataShort[2], dataShort[3]);
			dataShort += 4;
		}

		const auto setOffset = [&](const std::size_t index, const float x, const float y, const float z)
		{
			auto& target = pose[anim.names[index]];
			target.offset = D3DXVECTOR3(x, y, z);
			target.hasOffset = true;
		};

		const auto readFloats = [&](float* out)
		{
			std::memcpy(out, dataInt, sizeof(float) * 3);
			dataInt += 3;
		};

		// Animated offsets, stored as bytes or shorts inside a bounding range
		for (const auto type : { Game::PART_TYPE_SMALL_TRANS, Game::PART_TYPE_TRANS })
		{
			for (auto i = 0; i < counts[type]; ++i)
			{
				const auto index = *dataByte++;
				const auto size = static_cast<std::uint16_t>(*dataShort++);
				const auto keys = readKeys(size);

				float minimum[3], range[3];
				readFloats(minimum);
				readFloats(range);

				float value[3];
				for (auto k = 0; k < 3; ++k)
				{
					const auto read = [&](const int key)
					{
						return type == Game::PART_TYPE_SMALL_TRANS
							? static_cast<float>(randomByte[key * 3 + k])
							: static_cast<float>(static_cast<std::uint16_t>(randomShort[key * 3 + k]));
					};

					value[k] = minimum[k] + range[k] * (read(keys.first) + (read(keys.second) - read(keys.first)) * keys.blend);
				}

				if (type == Game::PART_TYPE_SMALL_TRANS) randomByte += (size + 1) * 3;
				else randomShort += (size + 1) * 3;

				setOffset(index, value[0], value[1], value[2]);
			}
		}

		for (auto i = 0; i < counts[Game::PART_TYPE_TRANS_NO_SIZE]; ++i)
		{
			const auto index = *dataByte++;
			float value[3];
			readFloats(value);
			setOffset(index, value[0], value[1], value[2]);
		}
	}

	// Mixes one pose into another; used to settle smoothly from the draw into the stance
	void CacPreview::BlendPose(Pose& pose, const Pose& over, const float weight)
	{
		for (const auto& [name, source] : over)
		{
			auto& target = pose[name];
			if (source.hasRotation)
			{
				if (target.hasRotation) D3DXQuaternionSlerp(&target.rotation, &target.rotation, &source.rotation, weight);
				else target.rotation = source.rotation;
				target.hasRotation = true;
			}
			if (source.hasOffset)
			{
				if (target.hasOffset) target.offset += (source.offset - target.offset) * weight;
				else target.offset = source.offset;
				target.hasOffset = true;
			}
		}
	}

	D3DXMATRIX CacPreview::Transform(const float* rotation, const float* offset)
	{
		const D3DXQUATERNION quat(rotation[0], rotation[1], rotation[2], rotation[3]);

		D3DXMATRIX matrix;
		D3DXMatrixRotationQuaternion(&matrix, &quat);
		matrix._41 = offset[0];
		matrix._42 = offset[1];
		matrix._43 = offset[2];
		return matrix;
	}

	// Walks the skeleton from the root and returns where every bone ends up
	std::vector<D3DXMATRIX> CacPreview::PoseBody(const Scene& scene, const Pose& pose)
	{
		const auto* model = scene.body;
		std::vector<D3DXMATRIX> bones(model->numBones);

		for (auto i = 0; i < model->numBones; ++i)
		{
			float rotation[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			float offset[3] = { 0.0f, 0.0f, 0.0f };

			const auto child = i - model->numRootBones;
			if (child >= 0)
			{
				for (auto k = 0; k < 4; ++k) rotation[k] = model->quats[child * 4 + k] / 32767.0f;
				for (auto k = 0; k < 3; ++k) offset[k] = model->trans[child * 3 + k];
			}

			const auto entry = pose.find(scene.bodyBones[i]);
			if (entry != pose.end())
			{
				if (entry->second.hasRotation)
				{
					const auto& quat = entry->second.rotation;
					rotation[0] = quat.x;
					rotation[1] = quat.y;
					rotation[2] = quat.z;
					rotation[3] = quat.w;
				}

				// Animation offsets are added to the rest position
				if (entry->second.hasOffset)
				{
					offset[0] += entry->second.offset.x;
					offset[1] += entry->second.offset.y;
					offset[2] += entry->second.offset.z;
				}
			}

			const auto local = Transform(rotation, offset);
			if (child >= 0)
			{
				const auto parent = i - model->parentList[child];
				D3DXMatrixMultiply(&bones[i], &local, &bones[parent]);
			}
			else
			{
				bones[i] = local;
			}
		}

		return bones;
	}

	// Moves every vertex with its bones and draws the result. Optionally reports the screen-facing bounds
	int CacPreview::DrawSkinned(IDirect3DDevice9* device, const Game::XModel* model, const std::vector<D3DXMATRIX>& bones, D3DXVECTOR3* mins, D3DXVECTOR3* maxs)
	{
		const auto& lod = model->lodInfo[0];
		if (!lod.modelSurfs || !lod.modelSurfs->surfs) return 0;

		static std::vector<Vertex> vertices;
		auto drawn = 0;

		for (auto s = 0; s < lod.numsurfs; ++s)
		{
			const auto& surf = lod.modelSurfs->surfs[s];
			if (!surf.verts0 || !surf.triIndices || !surf.vertCount || !surf.triCount) continue;

			vertices.resize(surf.vertCount);
			auto next = 0;

			const auto place = [&](const D3DXVECTOR3& position, const D3DXMATRIX& main)
			{
				const auto& source = surf.verts0[next];

				Game::vec2_t uv;
				Game::Vec2UnpackTexCoords(source.texCoord, &uv);

				Game::vec3_t normal;
				Game::Vec3UnpackUnitVec(source.normal, &normal);

				const D3DXVECTOR3 local(normal[0], normal[1], normal[2]);
				D3DXVECTOR3 turned;
				D3DXVec3TransformNormal(&turned, &local, &main);

				// Simple fixed light from the front left, above
				const auto facing = turned.x * 0.72f + turned.y * 0.36f + turned.z * 0.59f;
				const auto shade = static_cast<int>(255.0f * std::clamp(0.55f + 0.45f * facing, 0.0f, 1.0f));

				vertices[next++] = { position.x, position.y, position.z, D3DCOLOR_XRGB(shade, shade, shade), uv[0], uv[1] };

				if (mins && maxs)
				{
					D3DXVECTOR3 view;
					D3DXVec3TransformCoord(&view, &position, &Framing);
					D3DXVec3Minimize(mins, mins, &view);
					D3DXVec3Maximize(maxs, maxs, &view);
				}
			};

			// Bones are referenced by their offset in the game's matrix array (64 bytes each)
			const auto boneAt = [&](const int offset) -> const D3DXMATRIX&
			{
				const auto index = static_cast<std::size_t>(offset / 64);
				return bones[index < bones.size() ? index : 0];
			};

			if (!surf.deformed)
			{
				for (auto list = 0u; surf.vertList && list < surf.vertListCount; ++list)
				{
					const auto& matrix = boneAt(surf.vertList[list].boneOffset);
					for (auto i = 0; i < surf.vertList[list].vertCount && next < surf.vertCount; ++i)
					{
						const D3DXVECTOR3 source(surf.verts0[next].xyz);
						D3DXVECTOR3 moved;
						D3DXVec3TransformCoord(&moved, &source, &matrix);
						place(moved, matrix);
					}
				}
			}
			else
			{
				const auto* blend = surf.vertInfo.vertsBlend;
				for (auto extra = 0; blend && extra < 4; ++extra)
				{
					for (auto i = 0; i < surf.vertInfo.vertCount[extra] && next < surf.vertCount; ++i)
					{
						const D3DXVECTOR3 source(surf.verts0[next].xyz);
						const auto& main = boneAt(*blend++);

						D3DXVECTOR3 total(0.0f, 0.0f, 0.0f);
						auto remaining = 1.0f;
						for (auto k = 0; k < extra; ++k)
						{
							const auto& matrix = boneAt(*blend++);
							const auto weight = *blend++ / 65536.0f;

							D3DXVECTOR3 moved;
							D3DXVec3TransformCoord(&moved, &source, &matrix);
							total += moved * weight;
							remaining -= weight;
						}

						D3DXVECTOR3 moved;
						D3DXVec3TransformCoord(&moved, &source, &main);
						total += moved * remaining;
						place(total, main);
					}
				}
			}

			if (next != surf.vertCount) continue;

			IDirect3DBaseTexture9* texture = nullptr;
			const auto* material = model->materialHandles ? model->materialHandles[lod.surfIndex + s] : nullptr;
			if (material && material->textureTable)
			{
				for (auto t = 0; t < material->textureCount; ++t)
				{
					const auto& def = material->textureTable[t];
					if (def.semantic == Game::TS_COLOR_MAP && def.u.image)
					{
						texture = def.u.image->texture.basemap;
						break;
					}
				}
			}

			device->SetTexture(0, texture);
			device->SetTextureStageState(0, D3DTSS_COLOROP, texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);

			if (SUCCEEDED(device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, surf.vertCount, surf.triCount,
				surf.triIndices, D3DFMT_INDEX16, vertices.data(), sizeof(Vertex))))
			{
				++drawn;
			}
		}

		return drawn;
	}

	void CacPreview::RenderSoldier(IDirect3DDevice9* device)
	{
		const auto& scene = Current;
		if (!scene.body->baseMat || !scene.stance.data || !scene.draw.data) return;

		const auto seconds = static_cast<float>(Game::Sys_Milliseconds() - OpenedAt) / 1000.0f;

		// The standing stance loops; the weapon draw plays once over the upper body
		Pose pose;
		const auto stanceFrames = std::max<float>(scene.stance.data->numframes, 1.0f);
		ApplyAnim(scene.stance, std::fmod(seconds * scene.stance.data->framerate, stanceFrames), pose);

		const auto drawFrame = static_cast<float>(Game::Sys_Milliseconds() - DrawnAt) / 1000.0f * scene.draw.data->framerate;
		if (drawFrame < scene.draw.data->numframes)
		{
			Pose draw;
			ApplyAnim(scene.draw, drawFrame, draw);
			BlendPose(pose, draw, std::clamp((scene.draw.data->numframes - drawFrame) / 8.0f, 0.0f, 1.0f));
		}

		const auto posed = PoseBody(scene, pose);

		// For each model: how each of its bones moves its vertices from the rest position
		const auto follow = [&](const Game::XModel* model, const std::vector<std::string>& names)
		{
			std::vector<D3DXMATRIX> moves(model->numBones);
			for (auto i = 0; i < model->numBones; ++i)
			{
				const auto match = std::find(scene.bodyBones.begin(), scene.bodyBones.end(), names[i]);
				if (match != scene.bodyBones.end())
				{
					const auto rest = Transform(model->baseMat[i].quat, model->baseMat[i].trans);
					D3DXMATRIX inverse;
					D3DXMatrixInverse(&inverse, nullptr, &rest);
					D3DXMatrixMultiply(&moves[i], &inverse, &posed[match - scene.bodyBones.begin()]);
				}
				else if (i >= model->numRootBones)
				{
					// Bones the body does not have (the face) stay with their parent
					moves[i] = moves[i - model->parentList[i - model->numRootBones]];
				}
				else
				{
					D3DXMatrixIdentity(&moves[i]);
				}
			}
			return moves;
		};

		const auto bodyMoves = follow(scene.body, scene.bodyBones);
		std::vector<D3DXMATRIX> headMoves, gunMoves;
		if (scene.head && scene.head->baseMat) headMoves = follow(scene.head, scene.headBones);

		// Places the weapon on a hand, hiding the attachments the class does not have
		const auto hold = [&](const char* tag)
		{
			std::vector<D3DXMATRIX> moves;
			const auto hand = std::find(scene.bodyBones.begin(), scene.bodyBones.end(), tag);
			if (!scene.gun || !scene.gun->baseMat || hand == scene.bodyBones.end()) return moves;

			const auto& grip = posed[hand - scene.bodyBones.begin()];
			const auto rest = Transform(scene.gun->baseMat[0].quat, scene.gun->baseMat[0].trans);
			D3DXMATRIX inverse, move, hidden;
			D3DXMatrixInverse(&inverse, nullptr, &rest);
			D3DXMatrixMultiply(&move, &inverse, &grip);
			moves.assign(scene.gun->numBones, move);

			// A zero-sized transform makes the part's triangles vanish
			D3DXMatrixScaling(&hidden, 0.0f, 0.0f, 0.0f);
			hidden._41 = grip._41;
			hidden._42 = grip._42;
			hidden._43 = grip._43;

			const auto& loadout = scene.loadout;
			const auto optic = loadout.Has("acog") || loadout.Has("reflex") || loadout.Has("eotech") || loadout.Has("thermal");

			for (std::size_t i = 0; i < moves.size() && i < scene.gunBones.size(); ++i)
			{
				const auto& bone = scene.gunBones[i];
				const auto hide = (bone.starts_with("tag_acog") && !loadout.Has("acog"))
					|| (bone.starts_with("tag_red_dot") && !loadout.Has("reflex"))
					|| (bone.starts_with("tag_eotech") && !loadout.Has("eotech"))
					|| (bone.starts_with("tag_thermal") && !loadout.Has("thermal"))
					|| (bone == "tag_silencer" && !loadout.Has("silencer"))
					|| (bone == "tag_foregrip" && !loadout.Has("grip"))
					|| (bone == "tag_m203" && !loadout.Has("gl"))
					|| (bone == "tag_shotgun" && !loadout.Has("shotgun"))
					|| (bone == "tag_heartbeat" && !loadout.Has("heartbeat"))
					|| (bone == "tag_sight_on" && optic)
					|| (bone == "tag_sight_off" && !optic);

				if (hide) moves[i] = hidden;
			}
			return moves;
		};

		gunMoves = hold(scene.leftHanded ? "tag_weapon_left" : "tag_weapon_right");
		std::vector<D3DXMATRIX> secondMoves;
		if (scene.loadout.Has("akimbo")) secondMoves = hold("tag_weapon_left");

		D3DVIEWPORT9 viewport;
		device->GetViewport(&viewport);
		const auto aspect = static_cast<float>(viewport.Width) / static_cast<float>(viewport.Height);

		const auto drawAll = [&](D3DXVECTOR3* mins, D3DXVECTOR3* maxs)
		{
			DrawSkinned(device, scene.body, bodyMoves, mins, maxs);
			if (!headMoves.empty()) DrawSkinned(device, scene.head, headMoves, mins, maxs);
			if (!gunMoves.empty()) DrawSkinned(device, scene.gun, gunMoves, nullptr, nullptr);
			if (!secondMoves.empty()) DrawSkinned(device, scene.gun, secondMoves, nullptr, nullptr);
		};

		D3DXMATRIX turn;
		D3DXMatrixRotationZ(&turn, TURN);

		const auto setCamera = [&](const D3DXMATRIX& world, const float distance)
		{
			D3DXMATRIX view, projection;
			const D3DXVECTOR3 eye(distance, 0.0f, 0.0f);
			const D3DXVECTOR3 at(0.0f, 0.0f, 0.0f);
			const D3DXVECTOR3 up(0.0f, 0.0f, 1.0f);
			D3DXMatrixLookAtRH(&view, &eye, &at, &up);
			D3DXMatrixPerspectiveFovRH(&projection, FOV, aspect, 1.0f, distance * 4.0f);

			device->SetTransform(D3DTS_WORLD, &world);
			device->SetTransform(D3DTS_VIEW, &view);
			device->SetTransform(D3DTS_PROJECTION, &projection);
		};

		if (!Framed)
		{
			// First frame after opening: measure the posed soldier (without drawing it) so it fits the box
			D3DXVECTOR3 mins(FLT_MAX, FLT_MAX, FLT_MAX);
			D3DXVECTOR3 maxs(-FLT_MAX, -FLT_MAX, -FLT_MAX);
			Framing = turn;
			device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
			device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
			drawAll(&mins, &maxs);
			device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
			device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);

			if (mins.x > maxs.x) return;

			const auto tangent = std::tan(FOV * 0.5f);
			const auto halfWidth = (maxs.y - mins.y) * 0.5f;
			const auto halfHeight = (maxs.z - mins.z) * 0.5f;
			CameraDistance = std::max<float>(halfHeight / tangent, halfWidth * 1.3f / (tangent * aspect)) * 1.08f + (maxs.x - mins.x) * 0.5f;

			D3DXMATRIX center;
			D3DXMatrixTranslation(&center, -(mins.x + maxs.x) * 0.5f, -(mins.y + maxs.y) * 0.5f, -(mins.z + maxs.z) * 0.5f);
			D3DXMatrixMultiply(&Framing, &turn, &center);
			Framed = true;
		}

		setCamera(Framing, CameraDistance);
		drawAll(nullptr, nullptr);
	}

	// Runs on the graphics thread, just before the finished frame is shown
	void CacPreview::RenderModel(IDirect3DDevice9* device)
	{
		const std::lock_guard _(SceneMutex);
		if (!Current.body) return;

		IDirect3DSurface9* backBuffer = nullptr;
		IDirect3DSurface9* oldTarget = nullptr;
		IDirect3DSurface9* oldDepth = nullptr;
		IDirect3DSurface9* depth = nullptr;
		IDirect3DStateBlock9* state = nullptr;
		D3DSURFACE_DESC desc{};

		// Everything is created and released each frame so nothing blocks a device reset
		if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer))
			&& SUCCEEDED(backBuffer->GetDesc(&desc))
			&& SUCCEEDED(device->CreateDepthStencilSurface(desc.Width, desc.Height, D3DFMT_D24X8, desc.MultiSampleType, desc.MultiSampleQuality, TRUE, &depth, nullptr))
			&& SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &state))
			&& SUCCEEDED(device->GetRenderTarget(0, &oldTarget)))
		{
			device->GetDepthStencilSurface(&oldDepth);
			device->SetRenderTarget(0, backBuffer);
			device->SetDepthStencilSurface(depth);

			const auto width = static_cast<float>(desc.Width);
			const auto height = static_cast<float>(desc.Height);
			const D3DVIEWPORT9 viewport =
			{
				static_cast<DWORD>(width * BOX_X), static_cast<DWORD>(height * BOX_Y),
				static_cast<DWORD>(width * BOX_W), static_cast<DWORD>(height * BOX_H),
				0.0f, 1.0f
			};
			device->SetViewport(&viewport);

			const auto startedScene = SUCCEEDED(device->BeginScene());
			device->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);

			device->SetVertexShader(nullptr);
			device->SetPixelShader(nullptr);
			device->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);

			device->SetRenderState(D3DRS_ZENABLE, TRUE);
			device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
			device->SetRenderState(D3DRS_LIGHTING, FALSE);
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
			device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
			device->SetRenderState(D3DRS_FOGENABLE, FALSE);
			device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
			device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
			device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

			device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
			device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
			device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
			device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
			device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
			device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
			device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
			device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
			device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
			device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);

			RenderSoldier(device);

			if (startedScene) device->EndScene();

			device->SetRenderTarget(0, oldTarget);
			device->SetDepthStencilSurface(oldDepth);
			state->Apply();
		}

		if (state) state->Release();
		if (depth) depth->Release();
		if (oldDepth) oldDepth->Release();
		if (oldTarget) oldTarget->Release();
		if (backBuffer) backBuffer->Release();
	}

	void CacPreview::Draw()
	{
		const auto* context = Game::uiContext;
		const auto count = std::min<int>(context->openMenuCount, static_cast<int>(ARRAYSIZE(context->menuStack)));

		auto isClassMenu = false;

		for (auto i = 0; i < count; ++i)
		{
			const auto* menu = context->menuStack[i];
			if (menu && menu->window.name && std::string(menu->window.name).find("cac") != std::string::npos)
			{
				isClassMenu = true;
			}
		}

		if (!isClassMenu)
		{
			if (WasOpen)
			{
				const std::lock_guard _(SceneMutex);
				Current = {};
			}
			WasOpen = false;
			return;
		}

		if (!WasOpen)
		{
			WasOpen = true;
			SceneKey.clear();
			Slot = "primary";
			OpenedAt = Game::Sys_Milliseconds();

			const std::lock_guard _(SceneMutex);
			Framed = false;
		}

		// Which weapon to show: follow the highlighted menu entry or the weapon list that is open
		const auto focused = FocusedItem();
		std::string menus;
		for (auto i = 0; i < count; ++i)
		{
			const auto* menu = context->menuStack[i];
			if (menu && menu->window.name) menus += std::string(menu->window.name) + " ";
		}

		const auto focusedUpper = Upper(focused);
		const auto menusUpper = Upper(menus);
		if (focusedUpper.find("SECONDARY") != std::string::npos || menusUpper.find("SECONDARY") != std::string::npos
			|| menusUpper.find("PISTOL") != std::string::npos) Slot = "secondary";
		else if (focusedUpper.find("PRIMARY") != std::string::npos || menusUpper.find("PRIMARY") != std::string::npos) Slot = "primary";

		const auto* array = menusUpper.find("PRIVATE") != std::string::npos ? "privateMatchCustomClasses" : "customClasses";
		const auto index = FindClassIndex();

		auto loadout = ReadClass(array, index, Slot == "secondary" ? 1 : 0);
		if (loadout.weapon.empty()) loadout = ReadClass("customClasses", index, Slot == "secondary" ? 1 : 0);
		if (loadout.weapon.empty() || loadout.weapon == "none") loadout = {};

		const auto key = std::format("{}|{}|{}|{}", loadout.weapon, loadout.attachments[0], loadout.attachments[1], loadout.camo);
		if (key != SceneKey)
		{
			// Draw the weapon again when a different one comes out
			if (SceneKey.substr(0, SceneKey.find('|')) != loadout.weapon) DrawnAt = Game::Sys_Milliseconds();
			SceneKey = key;
			LoadScene(loadout);
		}

		std::string state = std::format("menus: {}\nfocused: {}\nusing: {} class {} {} = {}\n", menus, focused, array, index, Slot, key);
		for (const auto& variable : context->localVars.table)
		{
			if (!variable.name) continue;
			if (variable.type == Game::UILOCALVAR_INT) state += std::format("var {} = {}\n", variable.name, variable.u.integer);
			else if (variable.type == Game::UILOCALVAR_STRING) state += std::format("var {} = '{}'\n", variable.name, variable.u.string ? variable.u.string : "");
		}
		for (const auto* name : { "customClasses", "privateMatchCustomClasses" })
		{
			for (auto i = 0; i < 3; ++i)
			{
				const auto first = ReadClass(name, i, 0);
				const auto second = ReadClass(name, i, 1);
				state += std::format("{} {}: {} {} {} {} / {} {} {} {}\n", name, i, first.weapon, first.attachments[0], first.attachments[1], first.camo,
					second.weapon, second.attachments[0], second.attachments[1], second.camo);
			}
		}
		Report(state);

		if (Problem.empty()) return;

		auto* font = Game::R_RegisterFont("fonts/smallFont", 0);
		if (!font) return;

		float textColor[4] = { 1.0f, 1.0f, 0.0f, 1.0f };
		Game::R_AddCmdDrawText(Problem.data(), std::numeric_limits<int>::max(), font, 10.0f, 20.0f, 1.0f, 1.0f, 0.0f, textColor, Game::ITEM_TEXTSTYLE_SHADOWED);
	}

	CacPreview::CacPreview()
	{
		if (Dedicated::IsEnabled() || ZoneBuilder::IsEnabled())
		{
			return;
		}

		Scheduler::Loop(Draw, Scheduler::Pipeline::RENDERER);
		Renderer::OnBackendFrame(RenderModel);
	}
}
