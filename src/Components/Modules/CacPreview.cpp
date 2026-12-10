#include "CacPreview.hpp"

namespace Components
{
	namespace
	{
		// Part of the screen the soldier stands in (fractions of the screen size)
		constexpr auto BOX_X = 0.0f;
		constexpr auto BOX_Y = 0.18f;
		constexpr auto BOX_W = 0.28f;
		constexpr auto BOX_H = 0.70f;
	}

	std::vector<CacPreview::Part> CacPreview::Parts;
	std::mutex CacPreview::PartsMutex;
	D3DXMATRIX CacPreview::Framing;
	std::atomic<int> CacPreview::SurfacesDrawn{ 0 };
	std::string CacPreview::Status;
	bool CacPreview::WasOpen = false;

	int CacPreview::FindBone(const Game::XModel* model, const std::string& name)
	{
		for (auto i = 0; i < model->numBones; ++i)
		{
			const auto* bone = Game::SL_ConvertToString(model->boneNames[i]);
			if (bone && name == bone) return i;
		}

		return -1;
	}

	// Where a bone sits in the model's rest pose
	D3DXMATRIX CacPreview::BoneMatrix(const Game::XModel* model, const int bone)
	{
		const auto& base = model->baseMat[bone];
		const D3DXQUATERNION rotation(base.quat[0], base.quat[1], base.quat[2], base.quat[3]);

		D3DXMATRIX matrix;
		D3DXMatrixRotationQuaternion(&matrix, &rotation);
		matrix._41 = base.trans[0];
		matrix._42 = base.trans[1];
		matrix._43 = base.trans[2];
		return matrix;
	}

	// Moves the child so its first bone lands on the named bone of the body
	bool CacPreview::Attach(const Game::XModel* body, const Game::XModel* child, const std::string& tag, std::vector<Part>& parts)
	{
		if (!child || !child->baseMat || !child->numBones) return false;

		const auto bone = FindBone(body, tag);
		if (bone < 0) return false;

		const auto childRoot = BoneMatrix(child, 0);
		const auto target = BoneMatrix(body, bone);

		Part part{ child, {} };
		D3DXMATRIX inverse;
		D3DXMatrixInverse(&inverse, nullptr, &childRoot);
		D3DXMatrixMultiply(&part.attach, &inverse, &target);
		parts.push_back(part);
		return true;
	}

	// Temporary: writes skeletons, mesh weights and animation data to a file so posing can be built and checked offline
	void CacPreview::DumpModel(std::ofstream& out, const Game::XModel* model)
	{
		out << "model " << model->name << ' ' << static_cast<int>(model->numBones) << ' ' << static_cast<int>(model->numRootBones) << '\n';

		for (auto i = 0; i < model->numBones; ++i)
		{
			const auto* name = Game::SL_ConvertToString(model->boneNames[i]);
			const auto& base = model->baseMat[i];
			out << "bone " << i << ' ' << (name ? name : "?");

			const auto child = i - model->numRootBones;
			if (child >= 0)
			{
				out << ' ' << i - model->parentList[child];
				for (auto k = 0; k < 4; ++k) out << ' ' << model->quats[child * 4 + k];
				for (auto k = 0; k < 3; ++k) out << ' ' << std::format("{}", model->trans[child * 3 + k]);
			}
			else
			{
				out << " -1 0 0 0 32767 0 0 0";
			}

			for (const auto value : base.quat) out << ' ' << std::format("{}", value);
			for (const auto value : base.trans) out << ' ' << std::format("{}", value);
			out << '\n';
		}

		const auto& lod = model->lodInfo[0];
		if (!lod.modelSurfs || !lod.modelSurfs->surfs) return;

		for (auto s = 0; s < lod.numsurfs; ++s)
		{
			const auto& surf = lod.modelSurfs->surfs[s];
			if (!surf.verts0 || !surf.triIndices) continue;

			out << "surf " << s << ' ' << static_cast<int>(surf.deformed) << ' ' << surf.vertCount << ' ' << surf.triCount << '\n';

			out << "xyz";
			for (auto i = 0; i < surf.vertCount; ++i)
			{
				for (const auto value : surf.verts0[i].xyz) out << ' ' << std::format("{:.3f}", value);
			}

			out << "\ntris";
			for (auto i = 0; i < surf.triCount * 3; ++i) out << ' ' << surf.triIndices[i];

			out << "\nrigid";
			for (auto i = 0u; surf.vertList && i < surf.vertListCount; ++i)
			{
				out << ' ' << surf.vertList[i].boneOffset << ' ' << surf.vertList[i].vertCount;
			}

			const auto* counts = surf.vertInfo.vertCount;
			const auto blendSize = counts[0] + counts[1] * 3 + counts[2] * 5 + counts[3] * 7;
			out << "\nblend " << counts[0] << ' ' << counts[1] << ' ' << counts[2] << ' ' << counts[3];
			for (auto i = 0; surf.vertInfo.vertsBlend && i < blendSize; ++i) out << ' ' << surf.vertInfo.vertsBlend[i];
			out << '\n';
		}
	}

	void CacPreview::DumpAnim(std::ofstream& out, const Game::XAnimParts* anim)
	{
		out << "anim " << anim->name << ' ' << anim->numframes << ' ' << std::format("{}", anim->framerate) << ' ' << static_cast<int>(anim->flags);

		auto bones = 0;
		out << "\ncounts";
		for (const auto count : anim->boneCount) out << ' ' << static_cast<int>(count);
		bones = anim->boneCount[Game::PART_TYPE_ALL];

		out << "\nnames";
		for (auto i = 0; i < bones; ++i)
		{
			const auto* name = Game::SL_ConvertToString(anim->names[i]);
			out << ' ' << (name ? name : "?");
		}

		const auto write = [&out](const char* label, const auto* data, const unsigned int count)
		{
			out << '\n' << label;
			for (auto i = 0u; data && i < count; ++i) out << ' ' << static_cast<int>(data[i]);
		};

		write("dataByte", reinterpret_cast<const unsigned char*>(anim->dataByte), anim->dataByteCount);
		write("dataShort", anim->dataShort, anim->dataShortCount);
		write("dataInt", anim->dataInt, anim->dataIntCount);
		write("randomByte", reinterpret_cast<const unsigned char*>(anim->randomDataByte), anim->randomDataByteCount);
		write("randomShort", anim->randomDataShort, anim->randomDataShortCount);
		write("randomInt", anim->randomDataInt, anim->randomDataIntCount);
		if (anim->numframes >= 256) write("indices", anim->indices._2, anim->indexCount);
		out << '\n';
	}

	// Picks body, head and gun from what is loaded, and writes details to a file for the next step
	void CacPreview::PickModels()
	{
		std::unordered_map<std::string, const Game::XModel*> models;
		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XMODEL, [](Game::XAssetHeader header, void* data)
		{
			if (header.model && header.model->name)
			{
				static_cast<std::unordered_map<std::string, const Game::XModel*>*>(data)->emplace(header.model->name, header.model);
			}
		}, &models, false);

		const auto find = [&models](const std::string& name) -> const Game::XModel*
		{
			const auto entry = models.find(name);
			return entry == models.end() ? nullptr : entry->second;
		};

		std::vector<Part> parts;
		const auto* body = find("mp_body_op_sniper_ghillie_forest");
		const auto* head = find("head_op_sniper_ghillie_forest");
		const auto* gun = find("weapon_m4");

		auto hasHead = false;
		auto hasGun = false;

		std::ofstream info("cacpreview_pose.txt", std::ios::trunc);

		if (body && body->baseMat)
		{
			Part part{ body, {} };
			D3DXMatrixIdentity(&part.attach);
			parts.push_back(part);

			if (head && head->numBones)
			{
				const auto* root = Game::SL_ConvertToString(head->boneNames[0]);
				hasHead = root && Attach(body, head, root, parts);
			}

			hasGun = Attach(body, gun, "tag_weapon_right", parts);

			for (const auto* model : { body, head, gun })
			{
				if (model && model->baseMat) DumpModel(info, model);
			}
		}

		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XANIMPARTS, [](Game::XAssetHeader header, void* data)
		{
			const auto* anim = header.parts;
			if (!anim || !anim->name) return;

			for (const auto* wanted : { "pb_stand_alert", "pb_stand_alert_pistol", "pt_stand_core_pullout", "pt_stand_pullout_pose" })
			{
				if (!std::strcmp(anim->name, wanted)) DumpAnim(*static_cast<std::ofstream*>(data), anim);
			}
		}, &info, false);

		Status = std::format("body: {}, head: {}, gun: {}", body ? "ok" : "missing", hasHead ? "ok" : "missing", hasGun ? "ok" : "missing");

		const std::lock_guard _(PartsMutex);
		Parts = std::move(parts);
	}

	// Frames the body from the front: the camera sits at +X with Z up
	void CacPreview::SetCamera(IDirect3DDevice9* device)
	{
		const auto* body = Parts.front().model;
		const auto& bounds = body->bounds;

		// Leave head room above the body model
		const auto bottom = bounds.midPoint[2] - bounds.halfSize[2];
		const auto top = bounds.midPoint[2] + bounds.halfSize[2] + 12.0f;
		const auto halfHeight = std::max<float>((top - bottom) * 0.5f, 1.0f);
		const auto halfWidth = std::max<float>(std::max<float>(bounds.halfSize[0], bounds.halfSize[1]), 1.0f);

		D3DVIEWPORT9 viewport;
		device->GetViewport(&viewport);

		const auto aspect = static_cast<float>(viewport.Width) / static_cast<float>(viewport.Height);
		const auto fov = 0.35f;
		const auto tangent = std::tan(fov * 0.5f);
		const auto distance = std::max<float>(halfHeight / tangent, halfWidth / (tangent * aspect)) * 1.1f + halfWidth;

		D3DXMATRIX center, turn, view, projection;
		D3DXMatrixTranslation(&center, -bounds.midPoint[0], -bounds.midPoint[1], -(top + bottom) * 0.5f);
		D3DXMatrixRotationZ(&turn, -0.4f);
		D3DXMatrixMultiply(&Framing, &center, &turn);

		const D3DXVECTOR3 eye(distance, 0.0f, 0.0f);
		const D3DXVECTOR3 at(0.0f, 0.0f, 0.0f);
		const D3DXVECTOR3 up(0.0f, 0.0f, 1.0f);
		D3DXMatrixLookAtRH(&view, &eye, &at, &up);
		D3DXMatrixPerspectiveFovRH(&projection, fov, aspect, 1.0f, distance * 4.0f);

		device->SetTransform(D3DTS_VIEW, &view);
		device->SetTransform(D3DTS_PROJECTION, &projection);
	}

	int CacPreview::DrawSurfaces(IDirect3DDevice9* device, const Part& part)
	{
		const auto* model = part.model;
		const auto& lod = model->lodInfo[0];
		if (!lod.modelSurfs || !lod.modelSurfs->surfs) return 0;

		const auto* surfs = lod.modelSurfs->surfs;

		D3DXMATRIX world;
		D3DXMatrixMultiply(&world, &part.attach, &Framing);
		device->SetTransform(D3DTS_WORLD, &world);

		std::vector<Vertex> vertices;
		auto drawn = 0;

		for (auto s = 0; s < lod.numsurfs; ++s)
		{
			const auto& surf = surfs[s];
			if (!surf.verts0 || !surf.triIndices || !surf.vertCount || !surf.triCount) continue;

			vertices.resize(surf.vertCount);
			for (auto i = 0; i < surf.vertCount; ++i)
			{
				const auto& source = surf.verts0[i];

				Game::vec2_t uv;
				Game::Vec2UnpackTexCoords(source.texCoord, &uv);

				Game::vec3_t normal;
				Game::Vec3UnpackUnitVec(source.normal, &normal);

				const D3DXVECTOR3 local(normal[0], normal[1], normal[2]);
				D3DXVECTOR3 turned;
				D3DXVec3TransformNormal(&turned, &local, &part.attach);

				// Simple fixed light from the front left, above
				const auto facing = turned.x * 0.72f + turned.y * 0.36f + turned.z * 0.59f;
				const auto shade = static_cast<int>(255.0f * std::clamp(0.55f + 0.45f * facing, 0.0f, 1.0f));

				vertices[i] = { source.xyz[0], source.xyz[1], source.xyz[2], D3DCOLOR_XRGB(shade, shade, shade), uv[0], uv[1] };
			}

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

	// Runs on the graphics thread, just before the finished frame is shown
	void CacPreview::RenderModel(IDirect3DDevice9* device)
	{
		const std::lock_guard _(PartsMutex);
		if (Parts.empty()) return;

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

			SetCamera(device);

			auto drawn = 0;
			for (const auto& part : Parts)
			{
				drawn += DrawSurfaces(device, part);
			}
			SurfacesDrawn = drawn;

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
				const std::lock_guard _(PartsMutex);
				Parts.clear();
			}
			WasOpen = false;
			return;
		}

		if (!WasOpen)
		{
			WasOpen = true;
			PickModels();
		}

		auto* font = Game::R_RegisterFont("fonts/smallFont", 0);
		if (!font)
		{
			return;
		}

		float textColor[4] = { 1.0f, 1.0f, 0.0f, 1.0f };
		const auto status = std::format("{} ({} parts drawn)", Status, SurfacesDrawn.load());

		// Temporary debug line
		Game::R_AddCmdDrawText(status.data(), std::numeric_limits<int>::max(), font, 10.0f, 20.0f, 1.0f, 1.0f, 0.0f, textColor, Game::ITEM_TEXTSTYLE_SHADOWED);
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
