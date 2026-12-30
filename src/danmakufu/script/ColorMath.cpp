#include <algorithm>

#include "danmakufu/script/ColorMath.hpp"

using namespace danmakufu;
using namespace danmakufu::script;

//*******************************************************************
// ColorMath
//*******************************************************************
u8color4 ColorMath::ARGBToColor(ArgbColor c) {
  return u8color4(
    static_cast<u8>((c >> 16) & 0xff),
    static_cast<u8>((c >> 8) & 0xff),
    static_cast<u8>(c & 0xff),
    static_cast<u8>((c >> 24) & 0xff)
  );
}

ArgbColor ColorMath::ColorToARGB(u8color4 c) {
  return (static_cast<ArgbColor>(c.a()) << 24) | (static_cast<ArgbColor>(c.r()) << 16) |
         (static_cast<ArgbColor>(c.g()) << 8) | static_cast<ArgbColor>(c.b());
}

byte ColorMath::ClampColorByte(float v) { return static_cast<byte>(std::clamp(v, 0.0f, 255.0f)); }

ArgbColor ColorMath::MultiplyColor(ArgbColor a, ArgbColor b) {
  auto mulChannel = [](ArgbColor x, ArgbColor y, int shift) -> ArgbColor {
    return (((x >> shift) & 0xff) * ((y >> shift) & 0xff) / 255) << shift;
  };
  return mulChannel(a, b, 24) | mulChannel(a, b, 16) | mulChannel(a, b, 8) | mulChannel(a, b, 0);
}

irect ColorMath::ComputeAutoDeleteClip(const irect &stgFrame, const irect &clipBase) {
  return irect::fromLTRB(
    clipBase.left(), clipBase.top(), stgFrame.width() + clipBase.right(), stgFrame.height() + clipBase.bottom()
  );
}
