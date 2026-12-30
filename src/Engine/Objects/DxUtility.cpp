#include <algorithm>

#include "Objects/DxUtility.hpp"

using namespace danmakufu;

//*******************************************************************
// DxMath
//*******************************************************************
u8color4 DxMath::ARGBToColor(D3DCOLOR c) {
  return u8color4(
    static_cast<u8>((c >> 16) & 0xff),
    static_cast<u8>((c >> 8) & 0xff),
    static_cast<u8>(c & 0xff),
    static_cast<u8>((c >> 24) & 0xff)
  );
}

D3DCOLOR DxMath::ColorToARGB(u8color4 c) {
  return (static_cast<D3DCOLOR>(c.a()) << 24) | (static_cast<D3DCOLOR>(c.r()) << 16) |
         (static_cast<D3DCOLOR>(c.g()) << 8) | static_cast<D3DCOLOR>(c.b());
}

byte DxMath::ClampColorByte(float v) { return static_cast<byte>(std::clamp(v, 0.0f, 255.0f)); }

D3DCOLOR DxMath::MultiplyColor(D3DCOLOR a, D3DCOLOR b) {
  auto mulChannel = [](D3DCOLOR x, D3DCOLOR y, int shift) -> D3DCOLOR {
    return (((x >> shift) & 0xff) * ((y >> shift) & 0xff) / 255) << shift;
  };
  return mulChannel(a, b, 24) | mulChannel(a, b, 16) | mulChannel(a, b, 8) | mulChannel(a, b, 0);
}

irect DxMath::ComputeAutoDeleteClip(const irect &stgFrame, const irect &clipBase) {
  return irect::fromLTRB(
    clipBase.left(), clipBase.top(), stgFrame.width() + clipBase.right(), stgFrame.height() + clipBase.bottom()
  );
}

TextureFilter DxMath::ToTextureFilter(D3DTEXTUREFILTERTYPE f) {
  switch (f) {
  case D3DTEXF_POINT:
    return TextureFilter::Point;
  case D3DTEXF_LINEAR:
    return TextureFilter::Linear;
  case D3DTEXF_ANISOTROPIC:
    return TextureFilter::Anisotropic;
  default:
    return TextureFilter::None;
  }
}
