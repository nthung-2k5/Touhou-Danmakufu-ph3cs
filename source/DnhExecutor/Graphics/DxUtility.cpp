#include "DxUtility.hpp"

using namespace danmakufu;

//*******************************************************************
// DxMath
//*******************************************************************
void DxMath::ConstructRotationMatrix(D3DXMATRIX *mat, const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY,
                                     const D3DXVECTOR2 &angleZ) {
  float cx = angleX.x;
  float sx = angleX.y;
  float cy = angleY.x;
  float sy = angleY.y;
  float cz = angleZ.x;
  float sz = angleZ.y;
  float sx_sy = sx * sy;
  float sx_cy = sx * cy;

  mat->_11 = cy * cz - sx_sy * sz;
  mat->_12 = -cx * sz;
  mat->_13 = sy * cz + sx_cy * sz;
  mat->_14 = 0.0f;
  mat->_21 = cy * sz + sx_sy * cz;
  mat->_22 = cx * cz;
  mat->_23 = sy * sz - sx_cy * cz;
  mat->_24 = 0.0f;
  mat->_31 = -cx * sy;
  mat->_32 = sx;
  mat->_33 = cx * cy;
  mat->_41 = 0.0f;
  mat->_42 = 0.0f;
  mat->_43 = 0.0f;
  mat->_44 = 1.0f;
}

void DxMath::MatrixApplyScaling(D3DXMATRIX *mat, const D3DXVECTOR3 &scale) {
#ifdef __L_MATH_VECTORIZE
  __m128 v1 = Vectorize::SetF(scale.x, scale.y, scale.z, 1);
  __m128 v2, v3;

  v2 = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 0, 0, 3)>(v1, v1);
  v3 = Vectorize::Load(mat->m[0]);
  v3 = Vectorize::Mul(v3, v2);
  _mm_storeu_ps(mat->m[0], v3);

  v2 = Vectorize::Shuffle<_MM_SHUFFLE_R(1, 1, 1, 3)>(v1, v1);
  v3 = Vectorize::Load(mat->m[1]);
  v3 = Vectorize::Mul(v3, v2);
  _mm_storeu_ps(mat->m[1], v3);

  v2 = Vectorize::Shuffle<_MM_SHUFFLE_R(2, 2, 2, 3)>(v1, v1);
  v3 = Vectorize::Load(mat->m[2]);
  v3 = Vectorize::Mul(v3, v2);
  _mm_storeu_ps(mat->m[2], v3);
#else
  mat->_11 *= scale.x;
  mat->_12 *= scale.x;
  mat->_13 *= scale.x;
  mat->_21 *= scale.y;
  mat->_22 *= scale.y;
  mat->_23 *= scale.y;
  mat->_31 *= scale.z;
  mat->_32 *= scale.z;
  mat->_33 *= scale.z;
#endif
}

D3DXVECTOR4 DxMath::RotatePosFromXYZFactor(D3DXVECTOR4 &vec, D3DXVECTOR2 *angX, D3DXVECTOR2 *angY, D3DXVECTOR2 *angZ) {
  float vx = vec.x;
  float vy = vec.y;
  float vz = vec.z;
  float cx = angX->x;
  float sx = angX->y;
  float cy = angY->x;
  float sy = angY->y;
  float cz = angZ->x;
  float sz = angZ->y;
  if (angZ) {
    vec.x = vx * cz - vy * sz;
    vec.y = vx * sz + vy * cz;
    vx = vec.x;
    vy = vec.y;
  }
  if (angX) {
    vec.y = vy * cx - vz * sx;
    vec.z = vy * sx + vz * cx;
    vy = vec.y;
    vz = vec.z;
  }
  if (angY) {
    vec.x = vz * sy + vx * cy;
    vec.z = vz * cy - vx * sy;
  }
  return vec;
}

void DxMath::TransformVertex2D(VERTEX_TLX (&vert)[4], D3DXVECTOR2 *scale, D3DXVECTOR2 *angle, D3DXVECTOR2 *position,
                               D3DXVECTOR2 *textureSize) {
  // Vectorized / Unvectorized -> ~0.35 (x2.86 times)
#ifdef __L_MATH_VECTORIZE
  __m128 v1, v2, v3;
  float tmp[4];

  __m128 vPos = Vectorize::SetF(position->x, position->y, 0, 0);
  vPos = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 1, 0, 1)>(vPos, vPos);

  // Divide the UVs, textureSize should already be inverted
  v3 = Vectorize::SetF(textureSize->x, textureSize->y, 0, 0);
  v3 = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 1, 0, 1)>(v3, v3);

  for (size_t i = 0; i < 4; i += 2) { // 2 vertices at a time
    v1 = Vectorize::SetF(vert[i].texcoord.x, vert[i].texcoord.y, vert[i + 1].texcoord.x, vert[i + 1].texcoord.y);
    v1 = Vectorize::Mul(v1, v3);
    _mm_storeu_ps(tmp, v1);

    memcpy(&(vert[i + 0].texcoord), &tmp[0], sizeof(D3DXVECTOR2));
    memcpy(&(vert[i + 1].texcoord), &tmp[2], sizeof(D3DXVECTOR2));
  }

  // Initialize rotation factor and then scale

  v2 = Vectorize::SetF(angle->x, angle->y, 0, 0);
  v3 = Vectorize::SetF(scale->x, scale->y, 0, 0);

  v2 = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 1, 1, 0)>(v2, v2);
  v3 = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 1, 0, 1)>(v3, v3);

  v3 = Vectorize::Mul(v3, v2);

  for (size_t i = 0; i < 4; i += 2) { // 2 vertices at a time
    // Rotate

    v2 = Vectorize::SetF(
      vert[i + 0].position.x, vert[i + 0].position.y, vert[i + 1].position.x, vert[i + 1].position.y
    );

    v1 = Vectorize::Shuffle<_MM_SHUFFLE_R(0, 1, 0, 1)>(v2, v2);
    v1 = Vectorize::Mul(v1, v3);

    v2 = Vectorize::Shuffle<_MM_SHUFFLE_R(2, 3, 2, 3)>(v2, v2);
    v2 = Vectorize::Mul(v2, v3);

    v1 = Vectorize::AddSub(Vectorize::Shuffle<_MM_SHUFFLE_R(0, 2, 0, 2)>(v1, v2),
                           Vectorize::Shuffle<_MM_SHUFFLE_R(1, 3, 1, 3)>(v1, v2));

    // Translate

    v1 = Vectorize::Add(v1, vPos);
    _mm_storeu_ps(tmp, v1);

    memcpy(&(vert[i + 0].position), &tmp[0], sizeof(D3DXVECTOR2));
    memcpy(&(vert[i + 1].position), &tmp[2], sizeof(D3DXVECTOR2));
  }
#else
  vert[0].texcoord.x *= textureSize->x;
  vert[0].texcoord.y *= textureSize->y;
  vert[1].texcoord.x *= textureSize->x;
  vert[1].texcoord.y *= textureSize->y;
  vert[2].texcoord.x *= textureSize->x;
  vert[2].texcoord.y *= textureSize->y;
  vert[3].texcoord.x *= textureSize->x;
  vert[3].texcoord.y *= textureSize->y;

  for (size_t i = 0; i < 4; ++i) {
    D3DXVECTOR4 &vPos = vert[i].position;
    float px = vPos.x;
    float py = vPos.y;
    vPos.x = fmaf(px * angle->x - py * angle->y, scale->x, position->x);
    vPos.y = fmaf(px * angle->y + py * angle->x, scale->y, position->y);
  }
#endif
}
