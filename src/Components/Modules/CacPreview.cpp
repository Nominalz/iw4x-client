#include "CacPreview.hpp"
#include "FastFiles.hpp"
#include "Zones.hpp"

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

		// The soldiers IW4x keeps in its own small team fastfiles, one example of each side.
		// Picking one loads that fastfile, which is a few megabytes
		struct TeamSoldier
		{
			const char* name;
			const char* zone;
			const char* body;
			const char* head;
		};

		constexpr TeamSoldier TEAMS[] =
		{
			{ "Rangers", "iw4x_team_us_army", "mp_body_us_army_assault_a", "head_us_army_a" },
			{ "Delta Force", "iw4x_team_delta_multicam", "mp_body_delta_elite_assault_aa", "head_delta_elite_a" },
			{ "Navy SEALs", "iw4x_team_seals_udt", "mp_body_seal_udt_assault_a", "head_seal_udt_a" },
			{ "SAS", "iw4x_team_sas_urban", "mp_body_sas_urban_assault", "head_sas_a" },
			{ "GIGN", "iw4x_team_gign_paris", "mp_body_gign_paris_assault", "head_gign_a" },
			{ "Task Force 141 - Desert", "iw4x_team_socom_141_desert", "mp_body_desert_tf141_assault_a", "head_tf141_desert_a" },
			{ "Task Force 141 - Forest", "iw4x_team_socom_141_forest", "mp_body_forest_tf141_assault_a", "head_tf141_forest_a" },
			{ "Task Force 141 - Arctic", "iw4x_team_socom_141_arctic", "mp_body_tf141_assault_a", "head_tf141_arctic_a" },
			{ "Private Military", "iw4x_team_pmc_africa", "mp_body_pmc_africa_assault_a", "head_pmc_africa_a" },
			{ "Spetsnaz - Airborne", "iw4x_team_opforce_airborne", "mp_body_airborne_assault_a", "head_airborne_a" },
			{ "Spetsnaz - Arctic", "iw4x_team_opforce_arctic", "mp_body_opforce_arctic_assault_a", "head_opforce_arctic_a" },
			{ "Russian Army - Urban", "iw4x_team_opforce_urban", "mp_body_russian_military_assault_a", "head_russian_military_aa" },
			{ "Russian Army - Woodland", "iw4x_team_opforce_woodland", "mp_body_russian_military_assault_a_woodland", "head_russian_military_a" },
			{ "Russian Army - Snow", "iw4x_team_opforce_snow", "mp_body_russian_military_assault_a_arctic", "head_russian_military_aa_arctic" },
			{ "Russian Army - Airborne", "iw4x_team_opforce_air", "mp_body_russian_military_assault_a_airborne", "head_russian_military_aa" },
			{ "OpFor", "iw4x_team_opfor", "mp_body_opforce_arab_assault_a", "head_opforce_arab_a" },
			{ "Militia", "iw4x_team_militia", "mp_body_militia_assault_aa_blk", "head_militia_ba_blk" },
			{ "African Militia", "iw4x_team_opforce_africa", "mp_body_africa_militia_assault_a", "head_africa_militia_a_mp" },
			{ "Henchmen", "iw4x_team_opforce_henchmen", "mp_body_henchmen_assault_a", "head_henchmen_a" },
		};

		bool IsOneOf(const std::string& value, std::initializer_list<const char*> options)
		{
			return std::any_of(options.begin(), options.end(), [&](const char* option) { return value == option; });
		}
	}

	CacPreview::Scene CacPreview::Current;
	std::mutex CacPreview::SceneMutex;
	std::string CacPreview::Problem;
	bool CacPreview::WasOpen = false;
	std::vector<CacPreview::Faction> CacPreview::Factions;
	int CacPreview::Chosen = 0;
	std::unordered_set<std::string> CacPreview::LoadedZones;
	bool CacPreview::KeyWasDown = false;
	Dvar::Var CacPreview::PreviewFaction;
	int CacPreview::OpenedAt = 0;
	int CacPreview::DrawnAt = 0;
	bool CacPreview::GlassPass = false;
	IDirect3DPixelShader9* CacPreview::Shader = nullptr;
	IDirect3DDevice9* CacPreview::ShaderDevice = nullptr;
	std::string CacPreview::SceneKey;
	std::string CacPreview::Slot = "primary";
	bool CacPreview::Framed = false;
	D3DXMATRIX CacPreview::Framing;
	float CacPreview::CameraDistance = 0.0f;

	// Some installs keep an older copy of a team fastfile that this game cannot read,
	// and trying to load one of those shuts the game down. So look before leaping
	bool CacPreview::ZoneUsable(const std::string& zone)
	{
		std::string path = FastFiles::GetZoneLocation(zone.data());
		path.append(zone);
		path.append(".ff");

		std::ifstream file(path, std::ios::binary);
		char magic[8]{};
		unsigned int version = 0;
		if (!file.read(magic, sizeof(magic)) || !file.read(reinterpret_cast<char*>(&version), sizeof(version))) return false;
		if (std::string_view(magic, 4) != "IWff") return false;

		// The versions the game knows how to read
		return version == XFILE_VERSION || (version >= VERSION_ALPHA2 && version <= 360) || (version >= 423 && version <= 461);
	}

	// Every soldier the game has to hand, with the head that belongs to each body
	void CacPreview::FindFactions()
	{
		std::unordered_set<std::string> models;
		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XMODEL, [](Game::XAssetHeader header, void* data)
		{
			if (header.model && header.model->name) static_cast<std::unordered_set<std::string>*>(data)->emplace(header.model->name);
		}, &models, false);

		Factions.clear();

		for (const auto& team : TEAMS)
		{
			if (FastFiles::Exists(team.zone) && ZoneUsable(team.zone)) Factions.emplace_back(team.body, team.head, team.name, team.zone);
		}

		// Anything already in memory, such as the ghillie suits the menu loads by itself
		std::vector<Faction> loaded;

		for (const auto& body : models)
		{
			if (!body.starts_with("mp_body_")) continue;

			const auto suffix = body.substr(std::strlen("mp_body_"));

			// The heads are named the same way, give or take the side's spelling
			std::string head;
			for (const auto& candidate : { "head_" + suffix, "head_allies_" + suffix.substr(suffix.find('_') + 1) })
			{
				if (models.contains(candidate)) head = candidate;
			}
			if (head.empty()) continue;

			// A readable name: "op_sniper_ghillie_forest" becomes "OpFor Sniper Ghillie Forest"
			std::string name;
			std::string word;
			for (auto i = 0u; i <= suffix.size(); ++i)
			{
				if (i < suffix.size() && suffix[i] != '_')
				{
					word += suffix[i];
					continue;
				}

				if (word == "op" || word == "opforce") word = "OpFor";
				else if (word == "ally" || word == "allies" || word == "tf141") word = "Task Force 141";
				else if (word == "ranger") word = "Rangers";
				else if (word == "seal") word = "Navy SEALs";
				else if (word == "sas") word = "SAS";
				else if (word == "russian" || word == "spetsnaz") word = "Spetsnaz";
				else if (word == "militia") word = "Militia";
				else if (!word.empty()) word[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(word[0])));

				if (!word.empty()) name += (name.empty() ? "" : " ") + word;
				word.clear();
			}

			if (std::none_of(Factions.begin(), Factions.end(), [&](const Faction& known) { return known.body == body; }))
			{
				loaded.emplace_back(body, head, name, "");
			}
		}

		std::sort(loaded.begin(), loaded.end(), [](const Faction& first, const Faction& second) { return first.name < second.name; });
		Factions.insert(Factions.end(), loaded.begin(), loaded.end());
	}

	// F3 steps through them, and the choice is remembered
	void CacPreview::PickFaction()
	{
		if (Factions.empty()) return;

		const auto saved = PreviewFaction.get<int>();
		if (saved >= 0 && saved < static_cast<int>(Factions.size())) Chosen = saved;

		const auto down = Game::playerKeys[0].keys[Game::K_F3].down != 0;
		if (down && !KeyWasDown)
		{
			Chosen = (Chosen + 1) % static_cast<int>(Factions.size());
			PreviewFaction.set(Chosen);

			const std::lock_guard _(SceneMutex);
			Framed = false;
		}
		KeyWasDown = down;

		auto* font = Game::R_RegisterFont("fonts/smallFont", 0);
		if (!font) return;

		auto text = std::format("[F3]  {}   ({}/{})", Factions[Chosen].name, Chosen + 1, Factions.size());
		{
			const std::lock_guard _(SceneMutex);
			if (!Current.body || !Current.head) text += "   loading...";
		}
		float textColor[4] = { 1.0f, 1.0f, 1.0f, 0.75f };
		Game::R_AddCmdDrawText(text.data(), std::numeric_limits<int>::max(), font, 14.0f,
			Renderer::Height() - 12.0f, 1.0f, 1.0f, 0.0f, textColor, Game::ITEM_TEXTSTYLE_SHADOWED);
	}

	// The Create a Class menus keep what they are showing in these variables
	std::string CacPreview::MenuVariable(const std::string& name)
	{
		for (const auto& variable : Game::uiContext->localVars.table)
		{
			if (variable.name && variable.type == Game::UILOCALVAR_STRING && name == variable.name)
			{
				return variable.u.string ? variable.u.string : "";
			}
		}
		return {};
	}

	// Name of the highlighted entry of a menu
	std::string CacPreview::FocusedItem(const Game::menuDef_t* menu)
	{
		if (!menu || !menu->items) return {};

		for (auto i = 0; i < menu->itemCount; ++i)
		{
			const auto* item = menu->items[i];
			if (item && item->window.name && (item->window.dynamicFlags[0] & 2)) return item->window.name; // has focus
		}
		return {};
	}

	// What the soldier should hold: the class on screen, or whatever is being browsed
	CacPreview::Loadout CacPreview::PreviewLoadout()
	{
		const auto* context = Game::uiContext;
		const auto count = std::min<int>(context->openMenuCount, static_cast<int>(ARRAYSIZE(context->menuStack)));

		const auto* top = count > 0 ? context->menuStack[count - 1] : nullptr;
		const std::string topName = top && top->window.name ? top->window.name : "";
		const auto focused = FocusedItem(top);

		// Primary or secondary: follow the highlighted entry or the list that is open
		if (focused == "cac_primary" || topName.find("primary") != std::string::npos) Slot = "primary";
		else if (focused == "cac_secondary" || topName.find("secondary") != std::string::npos) Slot = "secondary";
		else if (topName == "cac_popup") Slot = "primary";

		const std::string prefix = Slot == "secondary" ? "loadoutSecondary" : "loadoutPrimary";

		Loadout loadout;
		loadout.weapon = MenuVariable(prefix);
		loadout.attachments[0] = MenuVariable(prefix + "Attachment");
		loadout.attachments[1] = MenuVariable(prefix + "Attachment2");
		loadout.camo = MenuVariable(prefix + "Camo");

		if (focused.starts_with("cac_weapon_"))
		{
			// Trying out a gun from a weapon list
			loadout = {};
			loadout.weapon = focused.substr(std::strlen("cac_weapon_"));
		}
		else if (focused.starts_with("cac_camo_"))
		{
			loadout.camo = focused.substr(std::strlen("cac_camo_"));
		}
		else if (topName.find("attachment") != std::string::npos)
		{
			const auto hovered = MenuVariable("ui_selected_ref");
			if (IsOneOf(hovered, { "acog", "reflex", "silencer", "grip", "gl", "akimbo", "thermal", "shotgun", "heartbeat", "fmj", "rof", "xmags", "eotech", "tactical" })
				&& !loadout.Has(hovered))
			{
				// A second attachment is added next to the first; otherwise it replaces it
				if (topName.find("2") != std::string::npos) loadout.attachments[1] = hovered;
				else loadout.attachments[0] = hovered;
			}
		}

		if (loadout.weapon.empty() || loadout.weapon == "none") loadout = {};
		return loadout;
	}

	// Soldiers kept in a team fastfile often have their pictures left on disk until a match
	// needs them. Nothing asks for them in the menu, so ask here
	void CacPreview::LoadTextures(const Game::XModel* model)
	{
		if (!model || !model->materialHandles) return;

		const auto& lod = model->lodInfo[0];
		for (auto s = 0; s < lod.numsurfs; ++s)
		{
			const auto* material = model->materialHandles[lod.surfIndex + s];
			for (auto t = 0; material && material->textureTable && t < material->textureCount; ++t)
			{
				auto* image = material->textureTable[t].u.image;
				if (!image || !image->delayLoadPixels || image->texture.basemap) continue;

				// The game's own reader, the one it uses when a picture is wanted mid-game
				Game::Image_LoadFromFileWithReader(image, reinterpret_cast<Game::Reader_t>(0x46CBF0));
			}
		}
	}

	// Finds the models and animations among the loaded assets
	void CacPreview::LoadScene(const Loadout& loadout)
	{
		// A soldier from another fastfile needs that file brought in first
		if (Chosen >= 0 && Chosen < static_cast<int>(Factions.size()))
		{
			const auto& zone = Factions[Chosen].zone;
			if (!zone.empty() && LoadedZones.emplace(zone).second)
			{
				Game::XZoneInfo info = { zone.data(), 1, 0 };
				Game::DB_LoadXAssets(&info, 1, 0);
			}
		}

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
		const auto chosen = Chosen >= 0 && Chosen < static_cast<int>(Factions.size()) ? Factions[Chosen] : Faction{ "mp_body_op_sniper_ghillie_forest", "head_op_sniper_ghillie_forest", {}, {} };
		scene.body = static_cast<const Game::XModel*>(find(models, chosen.body));
		scene.head = static_cast<const Game::XModel*>(find(models, chosen.head));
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

		LoadTextures(scene.body);
		LoadTextures(scene.head);
		LoadTextures(scene.gun);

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

	// See-through materials (shield window, sight lenses) use the game's "b0"/blend shaders
	bool CacPreview::IsGlass(const Game::Material* material)
	{
		if (!material || !material->techniqueSet || !material->techniqueSet->name) return false;

		const std::string name = material->techniqueSet->name;
		return name.find("_b0") != std::string::npos || name.find("blend") != std::string::npos;
	}

	// Colours a surface the way the game's own weapon shader does:
	//   colour + (camouflage - 0.5) * the colour map's alpha, then the light, then the shine
	void CacPreview::BuildShader(IDirect3DDevice9* device)
	{
		if (Shader && ShaderDevice == device) return;

		if (Shader) Shader->Release();
		Shader = nullptr;
		ShaderDevice = device;

		static const char* source =
			"ps_2_0\n"
			"dcl_2d s0\n"            // colour map
			"dcl_2d s1\n"            // camouflage
			"dcl_2d s2\n"            // specular map
			"dcl v0\n"               // light, with the reflected highlight in the alpha
			"dcl t0\n"
			"texld r0, t0, s0\n"
			"mul r1.xy, t0, c0\n"    // the camouflage repeats at its own rate
			"texld r1, r1, s1\n"
			"add r1.xyz, r1, -c1.x\n"
			"mul r1.xyz, r1, r0.w\n" // only where the colour map says the gun is painted
			"mul r1.xyz, r1, c0.z\n"
			"add r0.xyz, r0, r1\n"
			"mul r0.xyz, r0, v0\n"
			"mul r0.xyz, r0, c1.y\n"
			"texld r2, t0, s2\n"
			"mul r2.xyz, r2, v0.w\n"
			"mul r2.xyz, r2, c0.w\n"
			"add r0.xyz, r0, r2\n"
			"mov oC0, r0\n";

		ID3DXBuffer* code = nullptr;
		ID3DXBuffer* errors = nullptr;
		if (SUCCEEDED(D3DXAssembleShader(source, static_cast<UINT>(std::strlen(source)), nullptr, nullptr, 0, &code, &errors)) && code)
		{
			device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &Shader);
		}

		if (code) code->Release();
		if (errors) errors->Release();
	}

	// Sets up the textures and cut-out rule of one material
	bool CacPreview::ApplyMaterial(IDirect3DDevice9* device, const Game::Material* material)
	{
		const Game::GfxImage* color = nullptr;
		const Game::GfxImage* specular = nullptr;
		const Game::GfxImage* detail = nullptr;

		if (material && material->textureTable)
		{
			for (auto t = 0; t < material->textureCount; ++t)
			{
				const auto& def = material->textureTable[t];
				const std::string_view textureName = def.u.image && def.u.image->name ? def.u.image->name : "";
				const auto thermal = textureName.ends_with("_flir");

				if (def.semantic == Game::TS_COLOR_MAP && !thermal && !color) color = def.u.image;
				if (def.semantic == Game::TS_SPECULAR_MAP && !specular) specular = def.u.image;
				if (def.semantic == Game::TS_DETAIL_MAP && !detail) detail = def.u.image;
			}
		}

		// Cut-out parts (ghillie strands, mesh) use the game's "t0" shaders. Other materials keep
		// other things in the texture's alpha channel, so testing it would punch holes in them
		const std::string techset = material && material->techniqueSet && material->techniqueSet->name ? material->techniqueSet->name : "";
		const auto alphaTest = techset.find("_t0") != std::string::npos ? 0x3000u : 0u;

		// Temporary: record what each material provides, to chase down odd-looking soldiers
		static std::unordered_set<const Game::Material*> reported;
		if (material && reported.size() < 150 && reported.insert(material).second)
		{
			std::ofstream file("cacpreview_textures.txt", reported.size() == 1 ? std::ios::trunc : std::ios::app);
			file << std::format("material {} techset {}\n", material->info.name ? material->info.name : "?", techset);

			for (auto t = 0; material->textureTable && t < material->textureCount; ++t)
			{
				const auto& def = material->textureTable[t];
				if (!def.u.image) continue;

				D3DSURFACE_DESC desc{};
				DWORD levels = 0;
				auto* texture = def.u.image->texture.map;
				if (texture && def.u.image->mapType == 3)
				{
					texture->GetLevelDesc(0, &desc);
					levels = texture->GetLevelCount();
				}

				file << std::format("  semantic {} {} listed {}x{} loaded {}x{} levels {} format {} delayed {} semanticName {}\n",
					static_cast<int>(def.semantic), def.u.image->name ? def.u.image->name : "?", def.u.image->width, def.u.image->height,
					desc.Width, desc.Height, levels, static_cast<int>(desc.Format), def.u.image->delayLoadPixels ? 1 : 0, static_cast<int>(def.u.image->semantic));
			}

			for (auto i = 0; material->constantTable && i < material->constantCount; ++i)
			{
				const auto& entry = material->constantTable[i];
				file << std::format("  constant {} = {} {} {} {}\n", std::string(entry.name, strnlen(entry.name, sizeof(entry.name))),
					entry.literal[0], entry.literal[1], entry.literal[2], entry.literal[3]);
			}
		}

		const auto glass = IsGlass(material);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, glass);
		device->SetRenderState(D3DRS_ZWRITEENABLE, !glass);

		device->SetRenderState(D3DRS_ALPHATESTENABLE, alphaTest != 0);
		if (alphaTest)
		{
			device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
			device->SetRenderState(D3DRS_ALPHAREF, 96);
		}

		auto* base = color ? color->texture.basemap : nullptr;
		if (!base) return false;

		// Camouflage is a separate pattern, laid over the parts of the gun the colour map's
		// alpha channel marks as painted. The small "detail_" grain textures are left out
		const std::string detailName = detail && detail->name ? detail->name : "";
		auto* camo = detailName.starts_with("weapon_camo") ? detail->texture.basemap : nullptr;
		auto* shine = specular ? specular->texture.basemap : nullptr;

		// How often the pattern repeats, as the material asks
		auto tiling = 1.0f;
		for (auto i = 0; material->constantTable && i < material->constantCount; ++i)
		{
			const auto& entry = material->constantTable[i];
			const std::string name(entry.name, strnlen(entry.name, sizeof(entry.name)));
			if (name.starts_with("detail") && entry.literal[0] > 0.0f) tiling = std::clamp(entry.literal[0], 0.1f, 64.0f);
		}

		device->SetTexture(0, base);
		device->SetTexture(1, camo ? camo : base);
		device->SetTexture(2, shine ? shine : base);

		const float layers[4] = { tiling, tiling, camo ? 1.0f : 0.0f, shine ? 1.0f : 0.0f };
		const float levels[4] = { 0.5f, 1.5f, 0.0f, 0.0f };
		device->SetPixelShaderConstantF(0, layers, 1);
		device->SetPixelShaderConstantF(1, levels, 1);
		return true;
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

			// See-through surfaces are drawn after everything solid
			if (!mins && IsGlass(model->materialHandles ? model->materialHandles[lod.surfIndex + s] : nullptr) != GlassPass) continue;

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
				D3DXVec3TransformNormal(&turned, &turned, &Framing); // light stays with the camera
				D3DXVec3Normalize(&turned, &turned);

				// Light from the front left, above. The texture stage doubles it, so 128 is "unchanged"
				// Light from the front left, above (the shader scales this back up)
				const auto facing = turned.x * 0.72f + turned.y * -0.36f + turned.z * 0.59f;
				const auto shade = static_cast<int>(170.0f * std::clamp(0.8f + 0.5f * facing, 0.45f, 1.5f));

				// Highlight where the surface mirrors the light towards the camera
				const auto mirror = turned.x * 0.927f + turned.y * -0.194f + turned.z * 0.318f;
				const auto shine = static_cast<int>(255.0f * std::clamp(0.05f + 0.5f * std::pow(std::max<float>(mirror, 0.0f), 16.0f), 0.0f, 1.0f));

				vertices[next++] = { position.x, position.y, position.z, D3DCOLOR_ARGB(shine, shade, shade, shade), uv[0], uv[1] };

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

			if (!ApplyMaterial(device, model->materialHandles ? model->materialHandles[lod.surfIndex + s] : nullptr)) continue;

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
		GlassPass = false;
		drawAll(nullptr, nullptr);
		GlassPass = true;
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
			BuildShader(device);
			device->SetPixelShader(Shader);
			device->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);

			device->SetRenderState(D3DRS_ZENABLE, TRUE);
			device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
			device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
			device->SetRenderState(D3DRS_LIGHTING, FALSE);
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
			device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
			device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
			device->SetRenderState(D3DRS_FOGENABLE, FALSE);
			device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
			device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
			device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

			for (const DWORD stage : { 0, 1, 2 })
			{
				// Sharp textures at an angle
				device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
				device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
				device->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
				device->SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, 8);
				device->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
				device->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, 0);
				device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
			}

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
			FindFactions();
			SceneKey.clear();
			Slot = "primary";
			OpenedAt = Game::Sys_Milliseconds();

			const std::lock_guard _(SceneMutex);
			Framed = false;
		}

		PickFaction();
		const auto loadout = PreviewLoadout();

		const auto key = std::format("{}|{}|{}|{}|{}", Chosen, loadout.weapon, loadout.attachments[0], loadout.attachments[1], loadout.camo);
		if (key != SceneKey)
		{
			// Draw the weapon again when a different one comes out
			if (SceneKey.substr(0, SceneKey.find('|')) != loadout.weapon) DrawnAt = Game::Sys_Milliseconds();
			SceneKey = key;
			LoadScene(loadout);

			// The fastfile may still be loading, so try again next frame
			const std::lock_guard _(SceneMutex);
			if (!Current.body || !Current.head) SceneKey.clear();
		}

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

		PreviewFaction = Dvar::Register<int>("cac_preview_faction", 0, 0, 1024, Game::DVAR_ARCHIVE, "Which soldier the Create a Class preview shows");

		Scheduler::Loop(Draw, Scheduler::Pipeline::RENDERER);
		Renderer::OnBackendFrame(RenderModel);
	}
}
