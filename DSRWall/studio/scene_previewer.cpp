#include "scene_previewer.hpp"
#include "wallpaper_vs_bytes.h"
#include "wallpaper_ps_bytes.h"
#include <algorithm>
#include <cstring>

namespace dsr {

namespace {
struct alignas(16) PreviewCBData {
    float sourceSize[4];
    float outputSize[4];
    float panZoom[4];
    float colorParams[4];
    float toneParams[4];
    float fxParams[4];
    float audioParams[4];
    float spanParams[4];
    float clockParams[4];
    float clockLayout[4];
};
} // namespace

bool StudioScenePreviewer::Initialize(ID3D11Device* device, ID3D11DeviceContext* ctx) {
    m_device = device;
    m_ctx = ctx;
    if (!m_device || !m_ctx) return false;

    if (FAILED(m_device->CreateVertexShader(shaders::g_wallpaper_vs, sizeof(shaders::g_wallpaper_vs), nullptr, &m_vs))) {
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(shaders::g_wallpaper_ps, sizeof(shaders::g_wallpaper_ps), nullptr, &m_ps))) {
        return false;
    }

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(PreviewCBData);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbd, nullptr, &m_cb))) {
        return false;
    }

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    m_device->CreateSamplerState(&sd, &m_samp);

    return CreateTarget(m_heroTarget, 640, 360);
}

void StudioScenePreviewer::Shutdown() {
    m_thumbCache.clear();
    m_heroTarget = PreviewTarget{};
    m_samp.Reset();
    m_cb.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_ctx = nullptr;
    m_device = nullptr;
}

bool StudioScenePreviewer::CreateTarget(PreviewTarget& out, uint32_t w, uint32_t h) {
    if (!m_device) return false;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(m_device->CreateTexture2D(&td, nullptr, &out.tex))) return false;
    if (FAILED(m_device->CreateRenderTargetView(out.tex.Get(), nullptr, &out.rtv))) return false;
    if (FAILED(m_device->CreateShaderResourceView(out.tex.Get(), nullptr, &out.srv))) return false;
    out.width = w;
    out.height = h;
    return true;
}

void StudioScenePreviewer::DrawSceneToTarget(PreviewTarget& target, int sceneIndex, float timeSec, float aspect) {
    if (!m_ctx || !target.rtv || !m_vs || !m_ps || !m_cb) return;

    PreviewCBData cb{};
    cb.sourceSize[0] = static_cast<float>(target.width);
    cb.sourceSize[1] = static_cast<float>(target.height);
    cb.sourceSize[2] = 1.0f / cb.sourceSize[0];
    cb.sourceSize[3] = 1.0f / cb.sourceSize[1];
    cb.outputSize[0] = cb.sourceSize[0];
    cb.outputSize[1] = cb.sourceSize[1];
    cb.outputSize[2] = cb.sourceSize[2];
    cb.outputSize[3] = cb.sourceSize[3];
    cb.panZoom[2] = 1.0f;
    cb.colorParams[1] = 1.0f;
    cb.colorParams[2] = 1.0f;
    cb.toneParams[2] = 0.14f;
    cb.audioParams[3] = 3.0f; // Built-in live GPU scene
    cb.spanParams[3] = 1.0f;
    cb.clockLayout[0] = 0.85f;
    cb.clockLayout[1] = (std::max)(aspect, 1.0f);
    cb.clockLayout[2] = static_cast<float>(std::clamp(sceneIndex, 0, 35));
    cb.clockLayout[3] = timeSec;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_ctx->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        memcpy(mapped.pData, &cb, sizeof(cb));
        m_ctx->Unmap(m_cb.Get(), 0);
    }

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(target.width);
    vp.Height = static_cast<float>(target.height);
    vp.MaxDepth = 1.0f;

    ID3D11ShaderResourceView* nulls[4] = { nullptr, nullptr, nullptr, nullptr };
    m_ctx->PSSetShaderResources(0, 4, nulls);
    m_ctx->OMSetRenderTargets(1, target.rtv.GetAddressOf(), nullptr);
    m_ctx->RSSetViewports(1, &vp);
    m_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    m_ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    m_ctx->PSSetConstantBuffers(0, 1, m_cb.GetAddressOf());
    ID3D11SamplerState* samps[2] = { m_samp.Get(), m_samp.Get() };
    m_ctx->PSSetSamplers(0, 2, samps);
    m_ctx->Draw(3, 0);
    m_ctx->OMSetRenderTargets(0, nullptr, nullptr);
}

ID3D11ShaderResourceView* StudioScenePreviewer::RenderHeroScene(int sceneIndex, float timeSec, float aspect) {
    if (!m_heroTarget.srv) return nullptr;
    DrawSceneToTarget(m_heroTarget, sceneIndex, timeSec, aspect);
    return m_heroTarget.srv.Get();
}

ID3D11ShaderResourceView* StudioScenePreviewer::GetOrRenderThumbnail(int sceneIndex, float timeSec, bool animate) {
    auto it = m_thumbCache.find(sceneIndex);
    if (it == m_thumbCache.end()) {
        PreviewTarget pt{};
        if (!CreateTarget(pt, 320, 180)) return nullptr;
        DrawSceneToTarget(pt, sceneIndex, timeSec, 16.0f / 9.0f);
        auto res = m_thumbCache.emplace(sceneIndex, std::move(pt));
        return res.first->second.srv.Get();
    }
    if (animate) {
        DrawSceneToTarget(it->second, sceneIndex, timeSec, 16.0f / 9.0f);
    }
    return it->second.srv.Get();
}

} // namespace dsr
