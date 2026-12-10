#include "CacPreview.hpp"

namespace Components
{
	namespace
	{
		// Part of the screen the soldier stands in (fractions of the screen size)
		constexpr auto BOX_X = 0.02f;
		constexpr auto BOX_Y = 0.18f;
		constexpr auto BOX_W = 0.22f;
		constexpr auto BOX_H = 0.70f;
	}

	std::atomic<Game::XModel*> CacPreview::Model{ nullptr };
	std::atomic<int> CacPreview::SurfacesDrawn{ 0 };
	std::string CacPreview::Status;
	bool CacPreview::WasOpen = false;

	// Chooses a body model from whatever is loaded, and writes the full list to a file for debugging
	void CacPreview::PickModel()
	{
		std::vector<Game::XModel*> models;
		Game::DB_EnumXAssets(Game::XAssetType::ASSET_TYPE_XMODEL, [](Game::XAssetHeader header, void* data)
		{
			if (header.model && header.model->name)
			{
				static_cast<std::vector<Game::XModel*>*>(data)->push_back(header.model);
			}
		}, &models, false);

		std::ofstream list("cacpreview_models.txt", std::ios::trunc);
		Game::XModel* best = nullptr;
		auto bestScore = 0;
		auto bodies = 0;

		for (auto* model : models)
		{
			const std::string name = model->name;
			list << name << '\n';

			auto score = 1;
			if (name.starts_with("weapon_")) score = 2;
			if (name.starts_with("weapon_m4")) score = 3;
			if (name.find("body") != std::string::npos) score = 4;
			if (name.starts_with("mp_body_")) score = 5;
			if (score >= 4) ++bodies;

			if (score > bestScore)
			{
				best = model;
				bestScore = score;
			}
		}

		Status = std::format("{} models, {} bodies. Showing: {}", models.size(), bodies, best ? best->name : "nothing");
		Model = best;
	}

	void CacPreview::DrawSurfaces(IDirect3DDevice9* device, const Game::XModel* model)
	{
		const auto& lod = model->lodInfo[0];
		if (!lod.modelSurfs || !lod.modelSurfs->surfs) return;

		const auto* surfs = lod.modelSurfs->surfs;

		float mins[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
		float maxs[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
		for (auto s = 0; s < lod.numsurfs; ++s)
		{
			if (!surfs[s].verts0) continue;
			for (auto i = 0; i < surfs[s].vertCount; ++i)
			{
				for (auto axis = 0; axis < 3; ++axis)
				{
					mins[axis] = std::min<float>(mins[axis], surfs[s].verts0[i].xyz[axis]);
					maxs[axis] = std::max<float>(maxs[axis], surfs[s].verts0[i].xyz[axis]);
				}
			}
		}

		if (mins[0] > maxs[0]) return;

		D3DVIEWPORT9 viewport;
		device->GetViewport(&viewport);

		// Frame the model: the camera sits in front of it (+X) with Z up
		const auto halfHeight = std::max<float>((maxs[2] - mins[2]) * 0.5f, 1.0f);
		const auto halfWidth = std::max<float>(std::max<float>(maxs[0] - mins[0], maxs[1] - mins[1]) * 0.5f, 1.0f);
		const auto aspect = static_cast<float>(viewport.Width) / static_cast<float>(viewport.Height);
		const auto fov = 0.35f;
		const auto tangent = std::tan(fov * 0.5f);
		const auto distance = std::max<float>(halfHeight / tangent, halfWidth / (tangent * aspect)) * 1.1f + halfWidth;

		D3DXMATRIX center, turn, world, view, projection;
		D3DXMatrixTranslation(&center, -(mins[0] + maxs[0]) * 0.5f, -(mins[1] + maxs[1]) * 0.5f, -(mins[2] + maxs[2]) * 0.5f);
		D3DXMatrixRotationZ(&turn, -0.4f);
		D3DXMatrixMultiply(&world, &center, &turn);

		const D3DXVECTOR3 eye(distance, 0.0f, 0.0f);
		const D3DXVECTOR3 at(0.0f, 0.0f, 0.0f);
		const D3DXVECTOR3 up(0.0f, 0.0f, 1.0f);
		D3DXMatrixLookAtRH(&view, &eye, &at, &up);
		D3DXMatrixPerspectiveFovRH(&projection, fov, aspect, 1.0f, distance * 4.0f);

		device->SetTransform(D3DTS_WORLD, &world);
		device->SetTransform(D3DTS_VIEW, &view);
		device->SetTransform(D3DTS_PROJECTION, &projection);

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

				// Simple fixed light from the front left, above
				const auto facing = normal[0] * 0.72f + normal[1] * 0.36f + normal[2] * 0.59f;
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

		SurfacesDrawn = drawn;
	}

	// Runs on the graphics thread, just before the finished frame is shown
	void CacPreview::RenderModel(IDirect3DDevice9* device)
	{
		const auto* model = Model.load();
		if (!model) return;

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

			DrawSurfaces(device, model);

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
			Model = nullptr;
			WasOpen = false;
			return;
		}

		if (!WasOpen)
		{
			WasOpen = true;
			PickModel();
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
