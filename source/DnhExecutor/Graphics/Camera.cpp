#include "Camera.hpp"

#include "DirectGraphics.hpp"
#include "DxUtility.hpp"

using namespace danmakufu;
using namespace Math::Literals;

//*******************************************************************
// WorldCamera
//*******************************************************************
WorldCamera::WorldCamera() { reset(); }

WorldCamera::~WorldCamera() = default;

void WorldCamera::reset() {
  mAzimuth = 15.0_degf;
  mElevation = 45.0_degf;

  thisViewChanged_ = true;
  thisProjectionChanged_ = true;
}

Matrix4 WorldCamera::getLookAtMatrix() {
  Vector3 upVector{0, 1, 0};
  {
    const Matrix4 matRot = Matrix4::rotationY(mYaw) * Matrix4::rotationX(mPitch) * Matrix4::rotationZ(mRoll);
    upVector = matRot.transformPoint(upVector);
  }

  if (mCameraMode == Mode::LOOKAT) {
    return Matrix4::lookAt(mFocusPosition, mLookAtPosition, upVector);
  }

  // Standard Spherical to Cartesian:
  mCameraPosition = mFocusPosition + mRadius * Vector3{cos(mElevation) * cos(mAzimuth),
                                                       sin(mElevation),
                                                       cos(mElevation) * sin(mAzimuth)};

  Vector3 posTo = mFocusPosition;

  const Matrix4 matRot = Matrix4::rotationY(mYaw) * Matrix4::rotationX(mPitch);

  const Matrix4 mat = Matrix4::translation(mCameraPosition) * matRot * Matrix4::translation(-mCameraPosition);
  posTo = mat.transformPoint(posTo);

  return Matrix4::lookAt(mCameraPosition, posTo, upVector);
}

void WorldCamera::setWorldViewMatrix() {
  mViewMatrix = getLookAtMatrix();
  mInverseViewMatrix = mViewMatrix.inverted();
  mTransposeViewMatrix = mViewMatrix.transposed();
  {
    mTransposeViewMatrix._11 = mViewMatrix._11;
    mTransposeViewMatrix._12 = mViewMatrix._21;
    mTransposeViewMatrix._13 = mViewMatrix._31;
    mTransposeViewMatrix._21 = mViewMatrix._12;
    mTransposeViewMatrix._22 = mViewMatrix._22;
    mTransposeViewMatrix._23 = mViewMatrix._32;
    mTransposeViewMatrix._31 = mViewMatrix._13;
    mTransposeViewMatrix._32 = mViewMatrix._23;
    mTransposeViewMatrix._33 = mViewMatrix._33;
    mTransposeViewMatrix._14 = 0.0f;
    mTransposeViewMatrix._24 = 0.0f;
    mTransposeViewMatrix._34 = 0.0f;
    mTransposeViewMatrix._44 = 1.0f;
  }

  // UpdateDeviceProjectionMatrix();
}

void WorldCamera::setProjectionMatrix() {
  static Rad fov{45.0_degf};
  const float aspect = mProjectionWidth / mProjectionHeight;
  mProjectionMatrix = Matrix4::perspectiveProjection(fov, aspect, mNearClip, mFarClip);
  mInverseProjectionMatrix = mProjectionMatrix.inverted();
  // updateDeviceProjectionMatrix();
}

void WorldCamera::updateViewProjectionMatrix() {
  IDirect3DDevice9 *device = graph->GetDevice();

  mViewProjectionMatrix = mProjectionMatrix * mViewMatrix;
  device->SetTransform(D3DTS_VIEW, &mViewProjectionMatrix);
  device->SetTransform(D3DTS_PROJECTION, &mIdentityMatrix);
}

Vector2 WorldCamera::worldCoordinateToScreen(const Vector3 pos) {
  Vector2i size = mGraphics.getScreenSize();
  Vector2 ndc = mViewProjectionMatrix.transformPoint(pos).xy();
  return Vector2{(ndc.x() + 1) * size.x() / 2.0f, (1 - ndc.x()) * size.x() / 2.0f};
}

void WorldCamera::pushMatrixState() { mMatrixStateList.push_back(mViewProjectionMatrix); }

void WorldCamera::popMatrixState() {
  if (mMatrixStateList.empty()) return;

  mViewProjectionMatrix = mMatrixStateList.back();

  device->SetTransform(D3DTS_VIEW, mViewProjectionMatrix);
  device->SetTransform(D3DTS_PROJECTION, &mIdentityMatrix);

  mMatrixStateList.pop_back();
}

//*******************************************************************
// ScreenCamera
//*******************************************************************
void ScreenCamera::reset() {
  const DirectGraphics *graphics = DirectGraphics::GetBase();

  Vector2i size = graphics->getScreenSize();

  if (!mResetPosition) {
    mFocusPosition = static_cast<Vector2>(size) / 2;
  } else {
    mFocusPosition = *mResetPosition;
  }
  mRatio = {1.f, 1.f};

  mClipRange = {{0, 0}, size};

  mRotation = 0.0_radf;
}

void ScreenCamera::resetAll() {
  mResetPosition = {};
  reset();
}

Vector2 ScreenCamera::getTopLeftPosition() const { return getTopLeftPosition(mFocusPosition, mRatio, mClipRange); }

Vector2 ScreenCamera::getTopLeftPosition(const Vector2 focus, const float ratio) {
  return getTopLeftPosition(focus, {ratio, ratio});
}

Vector2 ScreenCamera::getTopLeftPosition(const Vector2 focus, const Vector2 ratio) {
  const Range2Di clip{{0, 0}, mGraphics.getScreenSize()};
  return getTopLeftPosition(focus, ratio, clip);
}

Vector2 ScreenCamera::getTopLeftPosition(const Vector2 focus, const Vector2 ratio, const Range2Di clip) {
  return static_cast<Vector2>(clip.center()) - (focus - static_cast<Vector2>(clip.topLeft())) * ratio;
}

void ScreenCamera::updateMatrix() {
  const Vector2 pos = getTopLeftPosition();

  mCameraMatrix = Matrix4::translation(Vector3::pad(pos));
  const Vector3 pivotOffset = Vector3::pad(mFocusPosition - pos);

  mCameraMatrix = mCameraMatrix * Matrix4::translation(pivotOffset) // Move to focus point
                  * Matrix4::rotationZ(mRotation)                   // Rotate
                  * Matrix4::translation(-pivotOffset)              // Move back
                  * Matrix4::scaling({mRatio, 1.0f});               // Scale

  if (mRotation != 0.0_radf) {
    float c = cosf(angleZ_);
    float s = sinf(angleZ_);
    float x = pos_.x - ltPos.x;
    float y = pos_.y - ltPos.y;

    matCamera_[3][0] = -(x * c) - (y * s) + x + ltPos.x;
    matCamera_[3][1] = (x * s) - (y * c) + y + ltPos.y;
  } else {
    matCamera_[3][0] = ltPos.x;
    matCamera_[3][1] = ltPos.y;
  }
}