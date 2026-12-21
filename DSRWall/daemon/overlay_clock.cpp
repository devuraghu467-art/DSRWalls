#include "overlay_clock.hpp"
#include <cstdint>
#include <vector>

namespace dsr {

// 5x7 crisp bitmap font for 14 glyphs: '0'-'9', ':', '%', ' ', '-'
static const uint8_t kFont5x7[14][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, // 2
    {0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E}, // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
    {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}, // :
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // %
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // space
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}  // -
};

void OverlayClock::SetEnabled(ID3D11Device* device, bool enabled) {
    if (enabled == m_enabled) return;
    if (!enabled) {
        m_srv.Reset();
        m_tex.Reset();
        m_enabled = false;
        return;
    }
    if (device && BuildAtlas(device)) {
        m_enabled = true;
    }
}

bool OverlayClock::BuildAtlas(ID3D11Device* device) {
    constexpr int kGlyphs = 14;
    constexpr int kCellW = 16;
    constexpr int kCellH = 24;
    constexpr int kAtlasW = kGlyphs * kCellW;
    constexpr int kAtlasH = kCellH;

    std::vector<uint8_t> pixels(kAtlasW * kAtlasH, 0);
    for (int g = 0; g < kGlyphs; ++g) {
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = kFont5x7[g][row];
            for (int col = 0; col < 5; ++col) {
                if ((bits & (1 << (4 - col))) != 0) {
                    int px0 = g * kCellW + 3 + col * 2;
                    int py0 = 5 + row * 2;
                    for (int dy = 0; dy < 2; ++dy) {
                        for (int dx = 0; dx < 2; ++dx) {
                            pixels[(py0 + dy) * kAtlasW + (px0 + dx)] = 255;
                        }
                    }
                }
            }
        }
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = kAtlasW;
    td.Height = kAtlasH;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem = pixels.data();
    init.SysMemPitch = kAtlasW;

    if (FAILED(device->CreateTexture2D(&td, &init, &m_tex))) return false;
    if (FAILED(device->CreateShaderResourceView(m_tex.Get(), nullptr, &m_srv))) return false;
    return true;
}

} // namespace dsr
