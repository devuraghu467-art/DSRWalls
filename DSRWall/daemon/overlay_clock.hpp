#pragma once
#include <d3d11.h>
#include <wrl/client.h>

namespace dsr {

class OverlayClock {
public:
    void SetEnabled(ID3D11Device* device, bool enabled);
    ID3D11ShaderResourceView* GetAtlasSRV() const { return m_srv.Get(); }
    bool IsEnabled() const { return m_enabled; }

private:
    bool BuildAtlas(ID3D11Device* device);

    bool m_enabled = false;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
};

} // namespace dsr
