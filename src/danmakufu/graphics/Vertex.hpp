#pragma once
#include "danmakufu/core/Math.hpp"

namespace danmakufu {

// The attribute encodings the engine's vertex types use (maps 1:1 onto glVertexArrayAttribFormat
// size/type/normalized triples - see PipelineCache::vertexArray()).
enum class VertexElementFormat : u8 {
  Float2,
  Float3,
  Float4,
  UByte4Norm, // 4 x uint8 -> normalized vec4 (colors)
};

struct VertexAttribute {
  u32 location;
  VertexElementFormat format;
  u32 offset;
  u32 bufferSlot = 0; // 0 for primary vertex data, 1+ for instance streams
};

#pragma pack(push, 1)

struct Vertex2D {
  vec3 position; // x, y, z
  u8color4 color{255};
  vec2 texCoord;

  static constexpr auto getLayout() {
    return std::array{
      VertexAttribute{
        .location = 0,
        .format = VertexElementFormat::Float3,
        .offset = offsetof(Vertex2D, position),
        .bufferSlot = 0,
      },
      VertexAttribute{
        .location = 1,
        .format = VertexElementFormat::UByte4Norm,
        .offset = offsetof(Vertex2D, color),
        .bufferSlot = 0,
      },
      VertexAttribute{
        .location = 2,
        .format = VertexElementFormat::Float2,
        .offset = offsetof(Vertex2D, texCoord),
        .bufferSlot = 0,
      },
    };
  }
};

struct Vertex3D {
  vec3 position;
  u8color4 color{255};
  vec2 texCoord;
  vec3 normal{0, 0, 1};

  // Locations match Vertex2D's layout (0=position, 1=color, 2=texCoord) plus 3=normal,
  // so the built-in shaders can share a single AppData struct across 2D/3D permutations.
  static constexpr auto getLayout() {
    return std::array{
      VertexAttribute{
        .location = 0,
        .format = VertexElementFormat::Float3,
        .offset = offsetof(Vertex3D, position),
        .bufferSlot = 0,
      },
      VertexAttribute{
        .location = 1,
        .format = VertexElementFormat::UByte4Norm,
        .offset = offsetof(Vertex3D, color),
        .bufferSlot = 0,
      },
      VertexAttribute{
        .location = 2,
        .format = VertexElementFormat::Float2,
        .offset = offsetof(Vertex3D, texCoord),
        .bufferSlot = 0,
      },
      VertexAttribute{
        .location = 3,
        .format = VertexElementFormat::Float3,
        .offset = offsetof(Vertex3D, normal),
        .bufferSlot = 0,
      },
    };
  }
};

struct InstanceData {
  u8color4 color{255};
  vec4 posEx;   // position, extraX
  vec4 scaleEx; // scale, extraY
  vec4 angleEx; // angle, extraZ

  static constexpr auto getLayout() {
    return std::array{
      VertexAttribute{
        .location = 4,
        .format = VertexElementFormat::UByte4Norm,
        .offset = offsetof(InstanceData, color),
        .bufferSlot = 1,
      },
      VertexAttribute{
        .location = 5,
        .format = VertexElementFormat::Float4,
        .offset = offsetof(InstanceData, posEx),
        .bufferSlot = 1,
      },
      VertexAttribute{
        .location = 6,
        .format = VertexElementFormat::Float4,
        .offset = offsetof(InstanceData, scaleEx),
        .bufferSlot = 1,
      },
      VertexAttribute{
        .location = 7,
        .format = VertexElementFormat::Float4,
        .offset = offsetof(InstanceData, angleEx),
        .bufferSlot = 1,
      },
    };
  }
};

#pragma pack(pop)
template <typename T>
concept IsVertexType = std::is_standard_layout_v<T> && requires(T t) { t.position; };

struct VertexBufferLayout {
  u32 slot;
  u32 pitch;
  bool perInstance; // advances once per instance instead of once per vertex
};

// Describes one vertex array's buffer slots + attributes (no GL objects owned).
struct VertexInputLayout {
  Vec<VertexBufferLayout> buffers;
  Vec<VertexAttribute> attributes;
};

// Generates pipeline vertex input descriptions for a single vertex type
template <IsVertexType V> VertexInputLayout createVertexInputLayout() {
  VertexInputLayout layout;

  // Primary vertex buffer description (Slot 0)
  layout.buffers.push_back({.slot = 0, .pitch = sizeof(V), .perInstance = false});

  // Map vertex attributes
  for (constexpr auto attribs = V::getLayout(); const auto &attr : attribs) {
    layout.attributes.push_back(attr);
  }

  return layout;
}

// Generates pipeline vertex input descriptions for instanced rendering (Vertex + Instance stream)
template <IsVertexType V, typename I> VertexInputLayout createInstancedInputLayout() {
  VertexInputLayout layout = createVertexInputLayout<V>();

  // Instance data buffer description (Slot 1)
  layout.buffers.push_back({.slot = 1, .pitch = sizeof(I), .perInstance = true});

  // Map instance attributes
  for (constexpr auto attribs = I::getLayout(); const auto &attr : attribs) {
    layout.attributes.push_back(attr);
  }

  return layout;
}
} // namespace danmakufu