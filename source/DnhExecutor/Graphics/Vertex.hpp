#pragma once
#include "Core/Math.hpp"

#include <glbinding/gl33/gl.h>
#include <globjects/Buffer.h>
#include <globjects/VertexArray.h>
#include <globjects/VertexAttributeBinding.h>

using namespace gl;

namespace danmakufu {
struct VertexAttribute {
  int location;
  int components;
  GLenum type; // e.g., GL_FLOAT
  bool normalized;
  uint32_t offset;
  int stream = 0; // 0 for vertex data, 1 for instance data
};

#pragma pack(push, 1)

struct Vertex2D {
  vec3 position; // x, y, z
  u8color4 color{255};
  vec2 texCoord;

  static constexpr auto getLayout() {
    return Array{
      VertexAttribute{
        .location = 0,
        .components = 3,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(Vertex2D, position),
      },
      VertexAttribute{
        .location = 1,
        .components = 4,
        .type = GL_UNSIGNED_BYTE,
        .normalized = true,
        .offset = offsetof(Vertex2D, color),
      },
      VertexAttribute{
        .location = 2,
        .components = 2,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(Vertex2D, texCoord),
      },
    };
  }
};

struct Vertex3D {
  vec3 position;
  u8color4 color{255};
  vec2 texCoord;
  vec3 normal{0, 0, 1};

  static constexpr auto getLayout() {
    return Array{
      VertexAttribute{
        .location = 0,
        .components = 3,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(Vertex3D, position),
      },
      VertexAttribute{
        .location = 2,
        .components = 4,
        .type = GL_UNSIGNED_BYTE,
        .normalized = true,
        .offset = offsetof(Vertex3D, color),
      },
      VertexAttribute{
        .location = 3,
        .components = 2,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(Vertex3D, texCoord),
      },
      VertexAttribute{
        .location = 1,
        .components = 3,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(Vertex3D, normal),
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
    return Array{
      // Note the stream = 1, and locations starting where Vertex ends
      VertexAttribute{
        .location = 4,
        .components = 4,
        .type = GL_UNSIGNED_BYTE,
        .normalized = true,
        .offset = offsetof(InstanceData, color),
        .stream = 1,
      },
      VertexAttribute{
        .location = 5,
        .components = 4,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(InstanceData, posEx),
        .stream = 1,
      },
      VertexAttribute{
        .location = 6,
        .components = 4,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(InstanceData, scaleEx),
        .stream = 1,
      },
      VertexAttribute{
        .location = 7,
        .components = 4,
        .type = GL_FLOAT,
        .normalized = false,
        .offset = offsetof(InstanceData, angleEx),
        .stream = 1,
      },
    };
  }
};

#pragma pack(pop)

template <typename T>
concept IsVertexType = std::is_standard_layout_v<T> && requires(T t) { t.position; };

template<IsVertexType V>
void setupVAO(globjects::VertexArray& vao, const globjects::Buffer& vbo) {
  for (constexpr auto attributes = V::getLayout(); const VertexAttribute& attr : attributes) {
    globjects::VertexAttributeBinding *binding = vao.binding(attr.location);

    binding->setBuffer(&vbo, 0, sizeof(V));
    binding->setFormat(
        attr.components,
        attr.type,
        attr.normalized,
        attr.offset
    );

    if (attr.stream > 0) {
      // This makes it "instanced" data
      binding->setDivisor(attr.stream);
    }

    vao.enable(attr.location);
  }
}
} // namespace danmakufu