#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <unordered_map>

namespace dsr {

class StudioScenePreviewer {
public:
    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* ctx);
    void Shutdown();

    ID3D11ShaderResourceView* RenderHeroScene(int sceneIndex, float timeSec, float aspect = 16.0f / 9.0f);
    ID3D11ShaderResourceView* GetOrRenderThumbnail(int sceneIndex, float timeSec = 4.2f, bool animate = false);

private:
    struct PreviewTarget {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
        uint32_t width = 0;
        uint32_t height = 0;
    };

    bool CreateTarget(PreviewTarget& out, uint32_t w, uint32_t h);
    void DrawSceneToTarget(PreviewTarget& target, int sceneIndex, float timeSec, float aspect);

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_ctx = nullptr;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_samp;

    PreviewTarget m_heroTarget;
    std::unordered_map<int, PreviewTarget> m_thumbCache;
};

} // namespace dsr
