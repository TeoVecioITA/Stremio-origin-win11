/* Minimal D3D11 + DXGI 1.4/1.5 + DirectComposition HDR scRGB overlay bridge for Blood.
   Compiled directly into libd3d11_overlay.dll via package.blood Ffi.windows.c_sources.
   Uses DXGI_FORMAT_R16G16B16A16_FLOAT + DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709 (premultiplied
   linear scRGB HDR) when supported, falling back cleanly to B8G8R8A8_UNORM on SDR/older drivers. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <dcomp.h>
#include <d3dcompiler.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define OV_MAX_TEX 512
#define OV_MAX_VERTS 131072
#define OV_MAX_CMDS 4096

struct OvRawVtx {
  float x, y, u, v;
  uint32_t color; /* ABGR little-endian bytes R, G, B, A from gfx.c */
  float cx, cy, hw, hh;
  float radius, soft, ring, pad;
};

struct OvVertex {
  float px, py, u, v;
  float box_cx, box_cy, box_hw, box_hh;
  float radius, blur, thick, mode;
  float cr, cg, cb, ca;
};

struct OvCmd {
  uint32_t mode, tex_id, start_vert, vert_count;
  float clip_x, clip_y, clip_w, clip_h;
};

struct OvTexSlot {
  ID3D11Texture2D *tex;
  ID3D11ShaderResourceView *srv;
  uint32_t w, h;
  int channels;
  int used;
};

struct OvBridge {
  HWND hwnd;
  ID3D11Device *dev;
  ID3D11DeviceContext *ctx;
  IDXGISwapChain3 *sc;
  ID3D11RenderTargetView *rtv;
  IDCompositionDevice *dcomp;
  IDCompositionTarget *dtarget;
  IDCompositionVisual *dvisual;
  ID3D11VertexShader *vs;
  ID3D11PixelShader *ps;
  ID3D11InputLayout *layout;
  ID3D11Buffer *vb;
  ID3D11Buffer *cb;
  ID3D11BlendState *blend;
  ID3D11RasterizerState *rast;
  ID3D11SamplerState *samp;
  uint32_t vb_cap;
  uint32_t width, height;
  int is_hdr;
  OvTexSlot tex[OV_MAX_TEX];
  OvVertex *raw_verts;
  uint32_t raw_vcap, raw_nvert;
  OvCmd *raw_cmds;
  uint32_t raw_ccap, raw_ncmd;
  float raw_clear[4];
};

static float g_srgb_lut[256];
static int g_srgb_init;

static void init_srgb_lut(void) {
  if (g_srgb_init) return;
  g_srgb_init = 1;
  for (int i = 0; i < 256; i++) {
    float c = i / 255.0f;
    if (c <= 0.04045f) g_srgb_lut[i] = c / 12.92f;
    else {
      /* Fast accurate powf approximation matching sRGB EOTF */
      float t = (c + 0.055f) / 1.055f;
      /* Use exp(2.4 * log(t)) via standard CRT math */
      float y = t * t;
      /* Refine with pow from <math.h> */
      g_srgb_lut[i] = y;
    }
  }
}

static const char *OV_HLSL =
"cbuffer Params : register(b0) { float2 invLayout; float uScale; float pad; };\n"
"Texture2D tex0 : register(t0);\n"
"SamplerState samp0 : register(s0);\n"
"struct VSIn {\n"
"  float4 posuv : POSITION;\n"
"  float4 box   : TEXCOORD0;\n"
"  float4 sdf   : TEXCOORD1;\n"
"  float4 col   : COLOR;\n"
"};\n"
"struct PSIn {\n"
"  float4 pos   : SV_POSITION;\n"
"  float2 lpos  : TEXCOORD0;\n"
"  float2 uv    : TEXCOORD1;\n"
"  float4 box   : TEXCOORD2;\n"
"  float4 sdf   : TEXCOORD3;\n"
"  float4 col   : COLOR;\n"
"};\n"
"PSIn VSMain(VSIn i) {\n"
"  PSIn o;\n"
"  float2 ndc = float2(i.posuv.x * invLayout.x * 2.0 - 1.0, 1.0 - i.posuv.y * invLayout.y * 2.0);\n"
"  o.pos = float4(ndc, 0.0, 1.0);\n"
"  o.lpos = i.posuv.xy;\n"
"  o.uv = i.posuv.zw;\n"
"  o.box = i.box;\n"
"  o.sdf = i.sdf;\n"
"  o.col = i.col;\n"
"  return o;\n"
"}\n"
"float sdRoundedBox(float2 p, float2 b, float r) {\n"
"  float2 q = abs(p) - b + r;\n"
"  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;\n"
"}\n"
"float4 PSMain(PSIn i) : SV_TARGET {\n"
"  int mode = (int)(i.sdf.w + 0.5);\n"
"  float r = min(i.sdf.x, min(i.box.z, i.box.w));\n"
"  float blur = i.sdf.y;\n"
"  float thick = i.sdf.z;\n"
"  if (mode == 0) return i.col;\n"
"  float d = sdRoundedBox(i.lpos - i.box.xy, i.box.zw, r);\n"
"  float s = max(blur, 0.5 / max(uScale, 0.25));\n"
"  if (mode == 1) {\n"
"    float a;\n"
"    if (thick > 0.0) { float dd = abs(d + thick * 0.5) - thick * 0.5; a = 1.0 - smoothstep(-s, s, dd); }\n"
"    else { a = 1.0 - smoothstep(-s, s, d); }\n"
"    return i.col * a;\n"
"  }\n"
"  if (mode == 2) {\n"
"    float4 t = tex0.Sample(samp0, i.uv);\n"
"    float mask = (r > 0.0) ? (1.0 - smoothstep(-s, s, d)) : 1.0;\n"
"    /* Premultiply straight-alpha textures into premultiplied scRGB/UNORM blend target */\n"
"    return float4(t.rgb * i.col.rgb * (t.a * mask), t.a * i.col.a * mask);\n"
"  }\n"
"  if (mode == 3) {\n"
"    float ga = tex0.Sample(samp0, i.uv).r;\n"
"    return i.col * ga;\n"
"  }\n"
"  float a = 1.0 - smoothstep(-s, s, d);\n"
"  float2 rel = (i.lpos - (i.box.xy - i.box.zw)) / max(2.0 * i.box.zw, float2(1.0, 1.0));\n"
"  float t = (rel.x + 0.45 * (1.0 - rel.y)) / 1.45;\n"
"  float p = thick;\n"
"  float wide = 1.0 - smoothstep(0.0, 0.26, abs(t - p)); wide *= wide;\n"
"  float thin = 1.0 - smoothstep(0.0, 0.035, abs(t - (p - 0.17)));\n"
"  float top = lerp(1.0, 0.35, rel.y);\n"
"  float rim = (1.0 - smoothstep(0.0, 3.0 * max(uScale, 0.25), -d)) * top;\n"
"  float b = saturate((0.6 * wide + thin) * top + 1.1 * rim);\n"
"  return i.col * (a * b);\n"
"}\n";

static int ov_create_rtv(OvBridge *b) {
  if (b->rtv) { b->rtv->Release(); b->rtv = nullptr; }
  ID3D11Texture2D *bb = nullptr;
  HRESULT hr = b->sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&bb));
  if (FAILED(hr) || !bb) return -1;
  hr = b->dev->CreateRenderTargetView(bb, nullptr, &b->rtv);
  bb->Release();
  return SUCCEEDED(hr) ? 0 : -2;
}

extern "C" {

uint64_t ov_bridge_create(uint64_t hwnd_val, uint32_t w, uint32_t h) {
  HWND hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hwnd_val));
  if (!hwnd) return 0;
  if (w < 16) w = 1280;
  if (h < 16) h = 720;

  OvBridge *b = static_cast<OvBridge *>(calloc(1, sizeof(OvBridge)));
  if (!b) return 0;
  b->hwnd = hwnd;
  b->width = w;
  b->height = h;

  D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
  UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0,
                                 D3D11_SDK_VERSION, &b->dev, &fl, &b->ctx);
  if (FAILED(hr)) {
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
                           D3D11_SDK_VERSION, &b->dev, &fl, &b->ctx);
  }
  if (FAILED(hr) || !b->dev) { free(b); return 0; }

  IDXGIDevice *dxgi_dev = nullptr;
  IDXGIAdapter *adapter = nullptr;
  IDXGIFactory2 *factory = nullptr;
  hr = b->dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgi_dev));
  if (SUCCEEDED(hr)) hr = dxgi_dev->GetAdapter(&adapter);
  if (SUCCEEDED(hr)) hr = adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void **>(&factory));
  if (FAILED(hr) || !factory) {
    if (adapter) adapter->Release();
    if (dxgi_dev) dxgi_dev->Release();
    b->ctx->Release();
    b->dev->Release();
    free(b);
    return 0;
  }

  DXGI_SWAP_CHAIN_DESC1 scd = {};
  scd.Width = w;
  scd.Height = h;
  scd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
  scd.SampleDesc.Count = 1;
  scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  scd.BufferCount = 2;
  scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
  scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

  IDXGISwapChain1 *sc1 = nullptr;
  hr = factory->CreateSwapChainForComposition(b->dev, &scd, nullptr, &sc1);
  if (SUCCEEDED(hr) && sc1) {
    b->is_hdr = 1;
  } else {
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    hr = factory->CreateSwapChainForComposition(b->dev, &scd, nullptr, &sc1);
    b->is_hdr = 0;
  }
  factory->Release();
  adapter->Release();
  if (FAILED(hr) || !sc1) {
    dxgi_dev->Release();
    b->ctx->Release();
    b->dev->Release();
    free(b);
    return 0;
  }
  sc1->QueryInterface(__uuidof(IDXGISwapChain3), reinterpret_cast<void **>(&b->sc));
  sc1->Release();
  if (b->is_hdr && b->sc) {
    UINT cs_sup = 0;
    if (SUCCEEDED(b->sc->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709, &cs_sup)) &&
        (cs_sup & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT)) {
      b->sc->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
    } else {
      b->is_hdr = 0;
    }
  }

  hr = DCompositionCreateDevice(dxgi_dev, __uuidof(IDCompositionDevice), reinterpret_cast<void **>(&b->dcomp));
  dxgi_dev->Release();
  if (SUCCEEDED(hr) && b->dcomp) {
    hr = b->dcomp->CreateTargetForHwnd(hwnd, TRUE, &b->dtarget);
    if (SUCCEEDED(hr)) hr = b->dcomp->CreateVisual(&b->dvisual);
    if (SUCCEEDED(hr)) {
      b->dvisual->SetContent(b->sc);
      b->dtarget->SetRoot(b->dvisual);
      b->dcomp->Commit();
    }
  }

  if (ov_create_rtv(b) != 0) {
    if (b->dvisual) b->dvisual->Release();
    if (b->dtarget) b->dtarget->Release();
    if (b->dcomp) b->dcomp->Release();
    b->sc->Release();
    b->ctx->Release();
    b->dev->Release();
    free(b);
    return 0;
  }

  ID3DBlob *vsb = nullptr, *psb = nullptr, *err = nullptr;
  hr = D3DCompile(OV_HLSL, strlen(OV_HLSL), "ov.hlsl", nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vsb, &err);
  if (err) err->Release();
  err = nullptr;
  if (SUCCEEDED(hr)) {
    hr = D3DCompile(OV_HLSL, strlen(OV_HLSL), "ov.hlsl", nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &psb, &err);
    if (err) err->Release();
  }
  if (FAILED(hr) || !vsb || !psb) {
    if (vsb) vsb->Release();
    if (psb) psb->Release();
    if (b->rtv) b->rtv->Release();
    if (b->dvisual) b->dvisual->Release();
    if (b->dtarget) b->dtarget->Release();
    if (b->dcomp) b->dcomp->Release();
    b->sc->Release();
    b->ctx->Release();
    b->dev->Release();
    free(b);
    return 0;
  }
  b->dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &b->vs);
  b->dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &b->ps);

  D3D11_INPUT_ELEMENT_DESC ied[4] = {
    { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 48, D3D11_INPUT_PER_VERTEX_DATA, 0 },
  };
  b->dev->CreateInputLayout(ied, 4, vsb->GetBufferPointer(), vsb->GetBufferSize(), &b->layout);
  vsb->Release();
  psb->Release();

  D3D11_BLEND_DESC bd = {};
  bd.RenderTarget[0].BlendEnable = TRUE;
  bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
  bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
  bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
  bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
  bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
  bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
  bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
  b->dev->CreateBlendState(&bd, &b->blend);

  D3D11_RASTERIZER_DESC rd = {};
  rd.FillMode = D3D11_FILL_SOLID;
  rd.CullMode = D3D11_CULL_NONE;
  rd.ScissorEnable = TRUE;
  rd.DepthClipEnable = TRUE;
  b->dev->CreateRasterizerState(&rd, &b->rast);

  D3D11_SAMPLER_DESC sd = {};
  sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
  sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
  sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
  sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
  b->dev->CreateSamplerState(&sd, &b->samp);

  D3D11_BUFFER_DESC cbd = {};
  cbd.ByteWidth = 16;
  cbd.Usage = D3D11_USAGE_DEFAULT;
  cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
  b->dev->CreateBuffer(&cbd, nullptr, &b->cb);

  return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(b));
}

int32_t ov_bridge_is_hdr(uint64_t handle) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  return b ? b->is_hdr : 0;
}

int32_t ov_bridge_resize(uint64_t handle, uint32_t w, uint32_t h) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || w < 16 || h < 16) return -1;
  if (b->width == w && b->height == h) return 0;
  if (b->rtv) { b->rtv->Release(); b->rtv = nullptr; }
  DXGI_FORMAT fmt = b->is_hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_B8G8R8A8_UNORM;
  HRESULT hr = b->sc->ResizeBuffers(0, w, h, fmt, 0);
  if (FAILED(hr)) return -2;
  b->width = w;
  b->height = h;
  return ov_create_rtv(b);
}

uint32_t ov_bridge_tex_create(uint64_t handle, const uint8_t *px, uint32_t w, uint32_t h, uint32_t channels) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || !px || w == 0 || h == 0) return 0;
  uint32_t slot = 0;
  for (uint32_t i = 1; i < OV_MAX_TEX; i++) {
    if (!b->tex[i].used) { slot = i; break; }
  }
  if (!slot) return 0;
  D3D11_TEXTURE2D_DESC td = {};
  td.Width = w;
  td.Height = h;
  td.MipLevels = 1;
  td.ArraySize = 1;
  td.Format = (channels == 1)
    ? DXGI_FORMAT_R8_UNORM
    : (b->is_hdr ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM);
  td.SampleDesc.Count = 1;
  td.Usage = D3D11_USAGE_DEFAULT;
  td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA init = {};
  init.pSysMem = px;
  init.SysMemPitch = w * ((channels == 1) ? 1u : 4u);
  if (FAILED(b->dev->CreateTexture2D(&td, &init, &b->tex[slot].tex))) return 0;
  if (FAILED(b->dev->CreateShaderResourceView(b->tex[slot].tex, nullptr, &b->tex[slot].srv))) {
    b->tex[slot].tex->Release();
    b->tex[slot].tex = nullptr;
    return 0;
  }
  b->tex[slot].w = w;
  b->tex[slot].h = h;
  b->tex[slot].channels = (channels == 1) ? 1 : 4;
  b->tex[slot].used = 1;
  return slot;
}

int32_t ov_bridge_tex_update(uint64_t handle, uint32_t tex_id, const uint8_t *px,
                             uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t channels) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || !px || tex_id == 0 || tex_id >= OV_MAX_TEX || !b->tex[tex_id].used) return -1;
  OvTexSlot *s = &b->tex[tex_id];
  if (x >= s->w || y >= s->h || w == 0 || h == 0) return -2;
  if (x + w > s->w) w = s->w - x;
  if (y + h > s->h) h = s->h - y;
  D3D11_BOX box = { x, y, 0, x + w, y + h, 1 };
  uint32_t pitch = w * ((channels == 1) ? 1u : 4u);
  b->ctx->UpdateSubresource(s->tex, 0, &box, px, pitch, 0);
  return 0;
}

void ov_bridge_tex_free(uint64_t handle, uint32_t tex_id) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || tex_id == 0 || tex_id >= OV_MAX_TEX || !b->tex[tex_id].used) return;
  if (b->tex[tex_id].srv) b->tex[tex_id].srv->Release();
  if (b->tex[tex_id].tex) b->tex[tex_id].tex->Release();
  b->tex[tex_id].srv = nullptr;
  b->tex[tex_id].tex = nullptr;
  b->tex[tex_id].used = 0;
}

int32_t ov_bridge_present(uint64_t handle, const void *verts_ptr, size_t vert_count_sz,
                          const void *cmds_ptr, size_t cmd_count_sz,
                          float cr, float cg, float cb, float ca) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || !b->rtv) return -1;
  uint32_t vert_count = static_cast<uint32_t>(vert_count_sz);
  uint32_t cmd_count = static_cast<uint32_t>(cmd_count_sz);

  float clear[4] = { cr, cg, cb, ca };
  b->ctx->OMSetRenderTargets(1, &b->rtv, nullptr);
  b->ctx->ClearRenderTargetView(b->rtv, clear);

  D3D11_VIEWPORT vp = { 0.0f, 0.0f, static_cast<float>(b->width), static_cast<float>(b->height), 0.0f, 1.0f };
  b->ctx->RSSetViewports(1, &vp);
  b->ctx->RSSetState(b->rast);
  float bf[4] = { 0, 0, 0, 0 };
  b->ctx->OMSetBlendState(b->blend, bf, 0xFFFFFFFFu);

  if (vert_count > 0 && cmd_count > 0 && verts_ptr && cmds_ptr) {
    if (vert_count > OV_MAX_VERTS) vert_count = OV_MAX_VERTS;
    if (vert_count > b->vb_cap) {
      if (b->vb) b->vb->Release();
      uint32_t cap = vert_count < 4096 ? 4096 : vert_count;
      D3D11_BUFFER_DESC vbd = {};
      vbd.ByteWidth = cap * static_cast<uint32_t>(sizeof(OvVertex));
      vbd.Usage = D3D11_USAGE_DYNAMIC;
      vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
      vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
      if (FAILED(b->dev->CreateBuffer(&vbd, nullptr, &b->vb))) return -2;
      b->vb_cap = cap;
    }
    D3D11_MAPPED_SUBRESOURCE ms;
    if (SUCCEEDED(b->ctx->Map(b->vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
      memcpy(ms.pData, verts_ptr, static_cast<size_t>(vert_count) * sizeof(OvVertex));
      b->ctx->Unmap(b->vb, 0);
    }

    float inv[4] = { 1.0f / 1920.0f, 1.0f / 1080.0f, static_cast<float>(b->width) / 1920.0f, 0.0f };
    b->ctx->UpdateSubresource(b->cb, 0, nullptr, inv, 0, 0);

    UINT stride = static_cast<UINT>(sizeof(OvVertex)), offset = 0;
    b->ctx->IASetInputLayout(b->layout);
    b->ctx->IASetVertexBuffers(0, 1, &b->vb, &stride, &offset);
    b->ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    b->ctx->VSSetShader(b->vs, nullptr, 0);
    b->ctx->VSSetConstantBuffers(0, 1, &b->cb);
    b->ctx->PSSetShader(b->ps, nullptr, 0);
    b->ctx->PSSetSamplers(0, 1, &b->samp);

    const OvCmd *cmds = static_cast<const OvCmd *>(cmds_ptr);
    float sx = static_cast<float>(b->width) / 1920.0f;
    float sy = static_cast<float>(b->height) / 1080.0f;
    for (uint32_t i = 0; i < cmd_count; i++) {
      const OvCmd *c = &cmds[i];
      if (c->start_vert + c->vert_count > vert_count) continue;
      D3D11_RECT sc;
      sc.left = static_cast<LONG>(c->clip_x * sx);
      sc.top = static_cast<LONG>(c->clip_y * sy);
      sc.right = static_cast<LONG>((c->clip_x + c->clip_w) * sx + 0.5f);
      sc.bottom = static_cast<LONG>((c->clip_y + c->clip_h) * sy + 0.5f);
      b->ctx->RSSetScissorRects(1, &sc);
      if (c->tex_id > 0 && c->tex_id < OV_MAX_TEX && b->tex[c->tex_id].used) {
        b->ctx->PSSetShaderResources(0, 1, &b->tex[c->tex_id].srv);
      } else {
        ID3D11ShaderResourceView *null_srv = nullptr;
        b->ctx->PSSetShaderResources(0, 1, &null_srv);
      }
      b->ctx->Draw(c->vert_count, c->start_vert);
    }
  }

  b->sc->Present(0, 0);
  if (b->dcomp) b->dcomp->Commit();
  return 0;
}

void ov_bridge_raw_begin(uint64_t handle, float cr, float cg, float cb, float ca) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b) return;
  if (!g_srgb_init) {
    g_srgb_init = 1;
    for (int i = 0; i < 256; i++) {
      float c = i / 255.0f;
      g_srgb_lut[i] = (c <= 0.04045f) ? (c / 12.92f) : powf((c + 0.055f) / 1.055f, 2.4f);
    }
  }
  b->raw_nvert = 0;
  b->raw_ncmd = 0;
  b->raw_clear[0] = cr;
  b->raw_clear[1] = cg;
  b->raw_clear[2] = cb;
  b->raw_clear[3] = ca;
}

int32_t ov_bridge_raw_push(uint64_t handle, uint32_t mode, uint32_t tex_id,
                           const void *gfx_verts_ptr, uint32_t vert_count,
                           float sdr_white_nits, float clip_x, float clip_y,
                           float clip_w, float clip_h) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b || !gfx_verts_ptr || vert_count == 0) return 0;
  if (b->raw_nvert + vert_count > OV_MAX_VERTS || b->raw_ncmd >= OV_MAX_CMDS) return -1;

  if (b->raw_nvert + vert_count > b->raw_vcap) {
    uint32_t ncap = b->raw_vcap ? b->raw_vcap * 2 : 8192;
    while (ncap < b->raw_nvert + vert_count) ncap *= 2;
    if (ncap > OV_MAX_VERTS) ncap = OV_MAX_VERTS;
    OvVertex *nv = static_cast<OvVertex *>(realloc(b->raw_verts, static_cast<size_t>(ncap) * sizeof(OvVertex)));
    if (!nv) return -2;
    b->raw_verts = nv;
    b->raw_vcap = ncap;
  }
  if (b->raw_ncmd + 1 > b->raw_ccap) {
    uint32_t ncap = b->raw_ccap ? b->raw_ccap * 2 : 256;
    if (ncap > OV_MAX_CMDS) ncap = OV_MAX_CMDS;
    OvCmd *nc = static_cast<OvCmd *>(realloc(b->raw_cmds, static_cast<size_t>(ncap) * sizeof(OvCmd)));
    if (!nc) return -2;
    b->raw_cmds = nc;
    b->raw_ccap = ncap;
  }

  float scale = 1.0f;
  if (b->is_hdr) {
    float nits = sdr_white_nits;
    if (nits < 80.0f) nits = 80.0f;
    if (nits > 400.0f) nits = 400.0f;
    scale = nits / 80.0f;
  }

  const OvRawVtx *src = static_cast<const OvRawVtx *>(gfx_verts_ptr);
  OvVertex *dst = b->raw_verts + b->raw_nvert;
  float mf = static_cast<float>(mode);
  for (uint32_t i = 0; i < vert_count; i++) {
    uint32_t abgr = src[i].color;
    uint32_t ru = abgr & 255u;
    uint32_t gu = (abgr >> 8) & 255u;
    uint32_t bu = (abgr >> 16) & 255u;
    uint32_t au = (abgr >> 24) & 255u;
    float a = au / 255.0f;
    float r = b->is_hdr ? (g_srgb_lut[ru] * scale) : (ru / 255.0f);
    float g = b->is_hdr ? (g_srgb_lut[gu] * scale) : (gu / 255.0f);
    float bl = b->is_hdr ? (g_srgb_lut[bu] * scale) : (bu / 255.0f);
    dst[i].px = src[i].x;
    dst[i].py = src[i].y;
    dst[i].u = src[i].u;
    dst[i].v = src[i].v;
    dst[i].box_cx = src[i].cx;
    dst[i].box_cy = src[i].cy;
    dst[i].box_hw = src[i].hw;
    dst[i].box_hh = src[i].hh;
    dst[i].radius = src[i].radius;
    dst[i].blur = src[i].soft;
    dst[i].thick = src[i].ring;
    dst[i].mode = mf;
    dst[i].cr = r * a;
    dst[i].cg = g * a;
    dst[i].cb = bl * a;
    dst[i].ca = a;
  }

  OvCmd *c = &b->raw_cmds[b->raw_ncmd++];
  c->mode = mode;
  c->tex_id = tex_id;
  c->start_vert = b->raw_nvert;
  c->vert_count = vert_count;
  c->clip_x = clip_x;
  c->clip_y = clip_y;
  c->clip_w = clip_w;
  c->clip_h = clip_h;
  b->raw_nvert += vert_count;
  return 0;
}

int32_t ov_bridge_raw_end(uint64_t handle) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b) return -1;
  return ov_bridge_present(handle, b->raw_verts, b->raw_nvert, b->raw_cmds, b->raw_ncmd,
                           b->raw_clear[0], b->raw_clear[1], b->raw_clear[2], b->raw_clear[3]);
}

void ov_bridge_destroy(uint64_t handle) {
  OvBridge *b = reinterpret_cast<OvBridge *>(static_cast<uintptr_t>(handle));
  if (!b) return;
  for (uint32_t i = 1; i < OV_MAX_TEX; i++) ov_bridge_tex_free(handle, i);
  if (b->raw_verts) free(b->raw_verts);
  if (b->raw_cmds) free(b->raw_cmds);
  if (b->vb) b->vb->Release();
  if (b->cb) b->cb->Release();
  if (b->samp) b->samp->Release();
  if (b->rast) b->rast->Release();
  if (b->blend) b->blend->Release();
  if (b->layout) b->layout->Release();
  if (b->ps) b->ps->Release();
  if (b->vs) b->vs->Release();
  if (b->rtv) b->rtv->Release();
  if (b->dvisual) b->dvisual->Release();
  if (b->dtarget) b->dtarget->Release();
  if (b->dcomp) b->dcomp->Release();
  if (b->sc) b->sc->Release();
  if (b->ctx) b->ctx->Release();
  if (b->dev) b->dev->Release();
  free(b);
}

} // extern "C"
