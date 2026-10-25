
#include "StgEnemy.hpp"
#include "StgIntersection.hpp"
#include "StgPlayer.hpp"
#include "StgShot.hpp"
#include "StgSystem.hpp"

// The hitbox debug visualizer's setup/render code below is D3D9-only (VERTEX_TLX, RenderObjectTLX,
// RenderShaderLibrary/D3DX-Effect-based shaders, ParticleRenderer2D) with no straightforward port
// to the new DxScriptParticleListObject2D/DxScriptPrimitiveObject2D + Rc<Program> API - it would
// need its geometry/shader setup rewritten from scratch, not just retyped. Left disabled
// (documented no-op breaking change, matching this session's established precedent for D3DX-
// Effect-era features with no fixed-uniform-Program equivalent) rather than guessed at; the
// intersection math itself (Work()'s space/target bookkeeping, IsIntersected, AddTarget/
// AddEnemyTarget*) is untouched and fully functional regardless.
// #define ENABLE_VISUALIZER

//*******************************************************************
// StgIntersectionManager
//*******************************************************************
StgIntersectionManager::StgIntersectionManager() {
  int screenWidth = static_cast<int>(danmakufu::Graphics::instance().renderWidth());
  int screenHeight = static_cast<int>(danmakufu::Graphics::instance().renderHeight());

  for (size_t iSpace = 0; iSpace < 3; iSpace++) {
    auto spaceRect = rect::fromLTRB(-100.f, -100.f, screenWidth + 100.f, screenHeight + 100.f);
    listSpace_.push_back(std::make_unique<StgIntersectionSpace>(this, spaceRect));
  }

  // Always initialized regardless of ENABLE_VISUALIZER - SetEnableVisualizer/GetVisualizerRenderSubLayer
  // are real, script-facing entry points read/written independent of whether the debug geometry itself builds.
  countCircleInstance_ = 0U;
  countLineVertex_ = 0U;
  bRenderIntersection_ = false;

  // Overridden by StgStageController::Initialize once StgStageInformation exists (relative
  // to GetShotObjectSubLayer()); this is only the pre-stage-start fallback.
  visualizerRenderSubLayer_ = 25;

#ifdef ENABLE_VISUALIZER
  {
    {
      ShaderManager *shaderManager = ShaderManager::GetBase();
      RenderShaderLibrary *shaderLib = shaderManager->GetRenderLib();

      // Create unmanaged shaders
      // ShaderManager is not in charge of releasing/restoring these effects,
      //    because that is done in RenderShaderLibrary

      shaderVisualizerCircle_ = shaderManager->CreateUnmanagedFromEffect(shaderLib->GetIntersectVisualShader1());
      shaderVisualizerCircle_->SetTechnique("Render");

      shaderVisualizerLine_ = shaderManager->CreateUnmanagedFromEffect(shaderLib->GetIntersectVisualShader2());
      shaderVisualizerLine_->SetTechnique("Render");
    }

    {
      objIntersectionVisualizerCircle_.reset(new DxScriptParticleListObject2D());
      objIntersectionVisualizerLine_.reset(new DxScriptPrimitiveObject2D());

      {
        ParticleRenderer2D *objParticleCircle = objIntersectionVisualizerCircle_->GetParticlePointer();

        objIntersectionVisualizerCircle_->SetPrimitiveType(D3DPT_TRIANGLESTRIP);
        objIntersectionVisualizerCircle_->SetShader(shaderVisualizerCircle_);

        uint16_t numEdge = 48u;
        objIntersectionVisualizerCircle_->SetVertexCount(numEdge + 1U);
        {
          Vec<uint16_t> index;
          index.resize(numEdge * 2U);
          for (uint16_t i = 0; i < numEdge; ++i) {
            index[i * 2U + 0] = i;
            index[i * 2U + 1] = 0;
          }
          index.push_back(1);
          index.push_back(0);
          objParticleCircle->SetVertexIndices(index);
        }

        VERTEX_TLX vert;
        vert.position = vec4(0, 0, 1, 1);
        vert.texcoord = vec2(0, 0);
        vert.diffuse_color = 0x80ffffff;

        objParticleCircle->RenderObjectTLX::SetVertex(0, vert);
        for (size_t i = 0; i < numEdge; ++i) {
          float angle = i / (float)numEdge * (float)GM_PI_X2;
          vert.position = vec4(cosf(angle), sinf(angle), 1, 1);
          objParticleCircle->RenderObjectTLX::SetVertex(i + 1, vert);
        }
      }

      {
        objIntersectionVisualizerLine_->SetPrimitiveType(D3DPT_TRIANGLELIST);
        objIntersectionVisualizerLine_->SetVertexShaderRendering(true);
        objIntersectionVisualizerLine_->SetVertexCount(65536U); // 10922 max renders

        objIntersectionVisualizerLine_->SetShader(shaderVisualizerLine_);
      }
    }
  }
#endif
}

StgIntersectionManager::~StgIntersectionManager() {}

void StgIntersectionManager::Work() {
#ifdef ENABLE_VISUALIZER
  objIntersectionVisualizerCircle_->CleanUp();
  objIntersectionVisualizerLine_->CleanUp();
  {
    RenderObjectTLX *objParticleLine = objIntersectionVisualizerLine_->GetRenderObject();
    VERTEX_TLX *ptrVert = objParticleLine->GetVertex(0);
    memset(ptrVert, 0x00, sizeof(VERTEX_TLX) * countLineVertex_);
  }
  countCircleInstance_ = 0U;
  countLineVertex_ = 0U;
#endif

  listEnemyTargetPoint_ = listEnemyTargetPointNext_;
  listEnemyTargetPointNext_.clear();

  size_t totalCheck = 0;
  size_t totalTarget = 0;

  for (auto &space : listSpace_) {
    auto listCheck = space->CreateIntersectionCheckList();

    for (auto &targetPair : listCheck) {
      auto &[targetA, targetB] = targetPair;

      if (targetA == nullptr || targetB == nullptr) continue;

      if (IsIntersected(targetA, targetB)) {
        auto ptrA = targetA->GetObject().lock();
        auto ptrB = targetB->GetObject().lock();

        if (ptrA) {
          ptrA->Intersect(targetA, targetB);
          ptrA->SetIntersected();
          if (ptrB) ptrA->AddIntersectedId(ptrB);
        }
        if (ptrB) {
          ptrB->Intersect(targetB, targetA);
          ptrB->SetIntersected();
          if (ptrA) ptrB->AddIntersectedId(ptrA);
        }
      }
    }

    totalCheck += listCheck.size();
    totalTarget += space->CountTarget();
    space->ClearTarget();
  }

  // ELogger's debug info panel (intersection count) is gone - see StgSystem.cpp's equivalent
  // comment for why (ELogger's own base class, `Logger`, doesn't exist anywhere in the repo).
}

void StgIntersectionManager::RenderVisualizer() {
#ifdef ENABLE_VISUALIZER
  if (!bRenderIntersection_) return;

  if (countCircleInstance_ > 0U) {
    objIntersectionVisualizerCircle_->Render();
  }
  if (countLineVertex_ > 0U) {
    objIntersectionVisualizerLine_->Render();
  }
#endif
}

void StgIntersectionManager::AddTarget(Rc<StgIntersectionTarget> target) {
  if (target == nullptr) return;
  // if (auto obj = target->GetObject().lock()) {
  {
    StgIntersectionTarget::Type type = target->GetTargetType();
    switch (type) {
    case StgIntersectionTarget::TYPE_PLAYER: {
      listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetA(target);
      break;
    }
    case StgIntersectionTarget::TYPE_PLAYER_SHOT:
    case StgIntersectionTarget::TYPE_PLAYER_SPELL: {
      listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetA(target);
      if (auto obj = target->GetObject().lock()) {
        bool bEraseShot = false;

        if (type == StgIntersectionTarget::TYPE_PLAYER_SHOT) {
          StgShotObject *shot = (StgShotObject *)obj.get();
          if (shot) bEraseShot = shot->IsEraseShot();
        } else if (type == StgIntersectionTarget::TYPE_PLAYER_SPELL) {
          StgPlayerSpellObject *spell = (StgPlayerSpellObject *)obj.get();
          if (spell) bEraseShot = spell->IsEraseShot();
        }

        if (bEraseShot) listSpace_[SPACE_PLAYERSHOT_ENEMYSHOT]->RegistTargetA(target);
      }
      break;
    }
    case StgIntersectionTarget::TYPE_ENEMY: {
      if (auto obj = target->GetObject().lock()) {
        listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target);
        listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetB(target);

        if (auto circle = std::dynamic_pointer_cast<StgIntersectionTarget_Circle>(target)) {
          auto objEnemy = std::dynamic_pointer_cast<StgEnemyObject>(obj);
          if (objEnemy) {
            ivec2 pos = {(int)circle->GetCircle().GetX(), (int)circle->GetCircle().GetY()};
            StgIntersectionTargetPoint tp;
            tp.SetObjectRef(objEnemy);
            tp.SetPoint(pos);
            listEnemyTargetPointNext_.push_back(tp);
          }
        }
      }

      break;
    }
    case StgIntersectionTarget::TYPE_ENEMY_SHOT: {
      listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target);
      listSpace_[SPACE_PLAYERSHOT_ENEMYSHOT]->RegistTargetB(target);
      break;
    }
    }
  }
}

void StgIntersectionManager::AddEnemyTargetToShot(Rc<StgIntersectionTarget> target) {
  // target->SetMortonNumber(-1);
  // target->ClearObjectIntersectedIdList();

  StgIntersectionTarget::Type type = target->GetTargetType();
  switch (type) {
  case StgIntersectionTarget::TYPE_ENEMY: {
    listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetB(target);

    if (auto circle = std::dynamic_pointer_cast<StgIntersectionTarget_Circle>(target)) {
      if (Rc<StgIntersectionObject> obj = target->GetObject().lock()) {
        if (Rc<StgEnemyObject> objEnemy = std::dynamic_pointer_cast<StgEnemyObject>(obj)) {
          ivec2 pos = {(int)circle->GetCircle().GetX(), (int)circle->GetCircle().GetY()};
          StgIntersectionTargetPoint tp;
          tp.SetObjectRef(objEnemy);
          tp.SetPoint(pos);
          listEnemyTargetPointNext_.push_back(tp);
        }
      }
    }

    break;
  }
  }
}

void StgIntersectionManager::AddEnemyTargetToPlayer(Rc<StgIntersectionTarget> target) {
  // target->SetMortonNumber(-1);
  // target->ClearObjectIntersectedIdList();

  StgIntersectionTarget::Type type = target->GetTargetType();
  switch (type) {
  case StgIntersectionTarget::TYPE_ENEMY: {
    listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target);
    break;
  }
  }
}

bool StgIntersectionManager::IsIntersected(StgIntersectionTarget *p1, StgIntersectionTarget *p2) {
  if (p1 != nullptr && p2 != nullptr) {
    StgIntersectionTarget::Shape shape1 = p1->GetShape();
    StgIntersectionTarget::Shape shape2 = p2->GetShape();

    if (shape1 == StgIntersectionTarget::SHAPE_CIRCLE && shape2 == StgIntersectionTarget::SHAPE_CIRCLE) {
      StgIntersectionTarget_Circle *c1 = dynamic_cast<StgIntersectionTarget_Circle *>(p1);
      StgIntersectionTarget_Circle *c2 = dynamic_cast<StgIntersectionTarget_Circle *>(p2);
      if (c1 == nullptr || c2 == nullptr) goto lab_fail;
      return DxIntersect::Circle_Circle(&c1->GetCircle(), &c2->GetCircle());
    } else if (shape1 == StgIntersectionTarget::SHAPE_LINE && shape2 == StgIntersectionTarget::SHAPE_LINE) {
      StgIntersectionTarget_Line *l1 = dynamic_cast<StgIntersectionTarget_Line *>(p1);
      StgIntersectionTarget_Line *l2 = dynamic_cast<StgIntersectionTarget_Line *>(p2);
      if (l1 == nullptr || l2 == nullptr) goto lab_fail;
      return DxIntersect::LineW_LineW(&l1->GetLine(), &l2->GetLine());
    } else if ((shape1 == StgIntersectionTarget::SHAPE_CIRCLE && shape2 == StgIntersectionTarget::SHAPE_LINE) ||
               (shape1 == StgIntersectionTarget::SHAPE_LINE && shape2 == StgIntersectionTarget::SHAPE_CIRCLE)) {
      StgIntersectionTarget_Circle *c = nullptr;
      StgIntersectionTarget_Line *l = nullptr;
      if (shape1 == StgIntersectionTarget::SHAPE_CIRCLE) {
        c = dynamic_cast<StgIntersectionTarget_Circle *>(p1);
        l = dynamic_cast<StgIntersectionTarget_Line *>(p2);
      } else {
        c = dynamic_cast<StgIntersectionTarget_Circle *>(p2);
        l = dynamic_cast<StgIntersectionTarget_Line *>(p1);
      }

      if (c == nullptr || l == nullptr) goto lab_fail;
      return DxIntersect::Circle_LineW(&c->GetCircle(), &l->GetLine());
    }
  }
lab_fail:
  return false;
}

void StgIntersectionManager::AddVisualization(Rc<StgIntersectionTarget> &target) {
#ifdef ENABLE_VISUALIZER
  if (!bRenderIntersection_ || target == nullptr) return;

  ParticleRenderer2D *objParticleCircle = objIntersectionVisualizerCircle_->GetParticlePointer();
  RenderObjectTLX *objParticleLine = objIntersectionVisualizerLine_->GetRenderObject();

  D3DCOLOR color = 0xffffffff;
  switch (target->GetTargetType()) {
  case StgIntersectionTarget::TYPE_PLAYER: {
    if (dynamic_cast<StgIntersectionTarget_Player *>(target.get())->IsGraze())
      color = D3DCOLOR_ARGB(192, 48, 212, 48);
    else
      color = D3DCOLOR_XRGB(0, 255, 0);
    break;
  }
  case StgIntersectionTarget::TYPE_PLAYER_SHOT:
    color = D3DCOLOR_XRGB(32, 32, 255);
    break;
  case StgIntersectionTarget::TYPE_PLAYER_SPELL:
    color = D3DCOLOR_XRGB(24, 224, 255);
    break;
  case StgIntersectionTarget::TYPE_ENEMY:
    color = D3DCOLOR_XRGB(255, 240, 16);
    break;
  case StgIntersectionTarget::TYPE_ENEMY_SHOT:
    color = D3DCOLOR_XRGB(255, 16, 16);
    break;
  }

  switch (target->GetShape()) {
  case StgIntersectionTarget::SHAPE_CIRCLE: {
    StgIntersectionTarget_Circle *pTarget = dynamic_cast<StgIntersectionTarget_Circle *>(target.get());
    DxCircle &circle = pTarget->GetCircle();

    objParticleCircle->SetInstancePosition(circle.GetX(), circle.GetY(), 0.0f);
    objParticleCircle->SetInstanceScale(circle.GetR(), 1.0f, 1.0f);
    objParticleCircle->SetInstanceColor(color);

    objParticleCircle->AddInstance();
    ++countCircleInstance_;

    break;
  }
  case StgIntersectionTarget::SHAPE_LINE: {
    if (countLineVertex_ >= (65536U / 6U) * 6U) break;

    StgIntersectionTarget_Line *pTarget = dynamic_cast<StgIntersectionTarget_Line *>(target.get());
    DxWidthLine &line = pTarget->GetLine();

    DxLine splitLines[2];
    size_t countSplit = DxIntersect::SplitWidthLine(splitLines, &line, 1.0f, true);

    if (countSplit > 0U) {
      vec2 posList[4] = {vec2(splitLines[0].GetX1(), splitLines[0].GetY1()),
                                vec2(splitLines[0].GetX2(), splitLines[0].GetY2()),
                                vec2(splitLines[1].GetX1(), splitLines[1].GetY1()),
                                vec2(splitLines[1].GetX2(), splitLines[1].GetY2())};

      VERTEX_TLX verts[4];
      for (size_t i = 0; i < 4; ++i) {
        verts[i].position = vec4(posList[i].x, posList[i].y, 1, 1);
        verts[i].texcoord = vec2(0, 0);
        verts[i].diffuse_color = 0x80000000 | (color & 0x00ffffff);
      }
      objParticleLine->SetVertex(countLineVertex_ + 0, verts[0]);
      objParticleLine->SetVertex(countLineVertex_ + 1, verts[1]);
      objParticleLine->SetVertex(countLineVertex_ + 2, verts[2]);
      objParticleLine->SetVertex(countLineVertex_ + 3, verts[1]);
      objParticleLine->SetVertex(countLineVertex_ + 4, verts[2]);
      objParticleLine->SetVertex(countLineVertex_ + 5, verts[3]);
      countLineVertex_ += 6U;
    }

    break;
  }
  }
#endif
}

//*******************************************************************
// StgIntersectionCheckList
//*******************************************************************
StgIntersectionCheckList::StgIntersectionCheckList() : count_(0) {}

void StgIntersectionCheckList::AddTargetPair(Rc<StgIntersectionTarget> &targetA,
                                             Rc<StgIntersectionTarget> &targetB) {
  auto pair = std::make_pair(targetA, targetB);
  if (listTargetPair_.size() <= count_) {
    listTargetPair_.push_back(pair);
  } else {
    listTargetPair_[count_] = pair;
  }
  ++count_;
}

//*******************************************************************
// StgIntersectionSpace
//*******************************************************************
StgIntersectionSpace::StgIntersectionSpace(StgIntersectionManager *manager, rect spaceRect)
    : manager(manager), spaceRect_(spaceRect) {}

bool StgIntersectionSpace::RegistTarget(ListTarget *pVec, Rc<StgIntersectionTarget> &target) {
  if (!spaceRect_.intersects(target->GetIntersectionSpaceRect())) return false;
  pVec->push_back(target);
  return true;
}

void StgIntersectionSpace::ClearTarget() {
  pairTargetList_.first.clear();
  pairTargetList_.second.clear();
}

Vec<StgIntersectionSpace::TargetCheckListPair> StgIntersectionSpace::CreateIntersectionCheckList() {
  ListTarget &listTargetA = pairTargetList_.first;
  ListTarget &listTargetB = pairTargetList_.second;

  Mutex &criticalSection = manager->GetLock();

  Vec<StgIntersectionSpace::TargetCheckListPair> res;

#ifdef ENABLE_VISUALIZER
  if (manager->IsEnableVisualizer()) {
    for (auto &pTarget : listTargetA)
      manager->AddVisualization(pTarget);
    for (auto &pTarget : listTargetB)
      manager->AddVisualization(pTarget);
  }
#endif

  if (listTargetA.size() > 0 && listTargetB.size() > 0) {
    auto CheckSpaceRect = [&](StgIntersectionTarget *targetA, StgIntersectionTarget *targetB) {
      if (targetA == nullptr || targetB == nullptr) return;

      auto &boundA = targetA->GetIntersectionSpaceRect();
      auto &boundB = targetB->GetIntersectionSpaceRect();

      if (boundA.intersects(boundB)) {
        Lock lock(criticalSection);

        res.push_back({targetA, targetB});
      }
    };

    // ParallelFor doesn't exist anywhere in the repo anymore (removed, not just moved, during the
    // Utility.hpp reorganization) - this is a performance optimization, not a correctness
    // requirement, so fall back to a plain sequential loop rather than reintroducing a parallel
    // utility of our own.
    if (listTargetA.size() >= listTargetB.size()) {
      for (size_t i = 0; i < listTargetA.size(); ++i) {
        auto &targetA = listTargetA[i];
        for (auto &targetB : listTargetB) {
          CheckSpaceRect(targetA.get(), targetB.get());
        }
      }
    } else {
      for (size_t i = 0; i < listTargetB.size(); ++i) {
        auto &targetB = listTargetB[i];
        for (auto &targetA : listTargetA) {
          CheckSpaceRect(targetA.get(), targetB.get());
        }
      }
    }

    /*
    //No multithreading mode
    for (auto itrA = pListTargetA->begin(); itrA != pListTargetA->end(); ++itrA) {
            StgIntersectionTarget* pTargetA = itrA->get();
            for (auto itrB = pListTargetB->begin(); itrB != pListTargetB->end(); ++itrB) {
                    StgIntersectionTarget* pTargetB = itrB->get();
                    CheckSpaceRect(pTargetA, pTargetB);
            }
    }
    */
  }

  return res;
}

//*******************************************************************
// StgIntersectionObject
//*******************************************************************
StgIntersectionObject::StgIntersectionObject() {
  bIntersected_ = false;
  intersectedCount_ = 0;
}

void StgIntersectionObject::Copy(StgIntersectionObject *src) {
  bIntersected_ = src->bIntersected_;
  intersectedCount_ = src->intersectedCount_;
  listIntersectedID_ = src->listIntersectedID_;
  listRelativeTarget_ = src->listRelativeTarget_;
}

void StgIntersectionObject::AddIntersectionRelativeTarget(Rc<StgIntersectionTarget> target) {
  IntersectionRelativeTarget newTarget;
  {
    DxShapeBase *pOrgShape = nullptr;
    switch (target->GetShape()) {
    case StgIntersectionTarget::SHAPE_CIRCLE:
      if (StgIntersectionTarget_Circle *pTarget = dynamic_cast<StgIntersectionTarget_Circle *>(target.get()))
        pOrgShape = new DxCircle(pTarget->GetCircle());
      break;
    case StgIntersectionTarget::SHAPE_LINE:
      if (StgIntersectionTarget_Line *pTarget = dynamic_cast<StgIntersectionTarget_Line *>(target.get()))
        pOrgShape = new DxWidthLine(pTarget->GetLine());
      break;
    }
    newTarget.orgShape = pOrgShape; // Original
  }
  newTarget.orgIntersectionRect = target->GetIntersectionSpaceRect();
  newTarget.relTarget = target; // Relative
  listRelativeTarget_.push_back(newTarget);
}

void StgIntersectionObject::ClearIntersectionRelativeTarget() {
  for (auto &iTargetPair : listRelativeTarget_)
    delete iTargetPair.orgShape;
  listRelativeTarget_.clear();
}

void StgIntersectionObject::UpdateIntersectionRelativeTarget(float posX, float posY, double angle) {
  // TODO: Make angle do something
  for (auto &iTargetList : listRelativeTarget_) {
    const DxShapeBase *pShapeOrg = iTargetList.orgShape;
    const rect &pRectOrg = iTargetList.orgIntersectionRect;
    StgIntersectionTarget *targetRel = iTargetList.relTarget.get();

    StgIntersectionTarget::Shape shape = targetRel->GetShape();
    if (shape == StgIntersectionTarget::SHAPE_CIRCLE) {
      const DxCircle *pCircleOrg = dynamic_cast<const DxCircle *>(pShapeOrg);
      DxCircle &shapeRel = dynamic_cast<StgIntersectionTarget_Circle *>(targetRel)->GetCircle();

      shapeRel.SetX(pCircleOrg->GetX() + posX);
      shapeRel.SetY(pCircleOrg->GetY() + posY);
    } else if (shape == StgIntersectionTarget::SHAPE_LINE) {
      const DxWidthLine *pLineOrg = dynamic_cast<const DxWidthLine *>(pShapeOrg);
      DxWidthLine &shapeRel = dynamic_cast<StgIntersectionTarget_Line *>(targetRel)->GetLine();

      shapeRel.SetX1(pLineOrg->GetX1() + posX);
      shapeRel.SetY1(pLineOrg->GetY1() + posY);
      shapeRel.SetX2(pLineOrg->GetX2() + posX);
      shapeRel.SetY2(pLineOrg->GetY2() + posY);
    } else
      continue;

    targetRel->SetIntersectionSpace(
        rect::fromLTRB(pRectOrg.left() + posX, pRectOrg.top() + posY, pRectOrg.right() + posX, pRectOrg.bottom() + posY));
  }
}

void StgIntersectionObject::RegistIntersectionRelativeTarget(StgIntersectionManager *manager) {
  for (auto &iTargetList : listRelativeTarget_) {
    if (iTargetList.orgShape) manager->AddTarget(iTargetList.relTarget);
  }
}

int StgIntersectionObject::GetDxScriptObjectID() {
  int res = DxScript::ID_INVALID;
  DxScriptObjectBase *objBase = dynamic_cast<DxScriptObjectBase *>(this);
  if (objBase) res = objBase->GetObjectID();
  return res;
}

//*******************************************************************
// StgIntersectionTarget
//*******************************************************************
StgIntersectionTarget::StgIntersectionTarget() {}

String StgIntersectionTarget::infoAsString() {
  String res;
  res += "type[";
  switch (typeTarget_) {
  case TYPE_PLAYER:
    res += "PLAYER";
    break;
  case TYPE_PLAYER_SHOT:
    res += "PLAYER_SHOT";
    break;
  case TYPE_PLAYER_SPELL:
    res += "PLAYER_SPEL";
    break;
  case TYPE_ENEMY:
    res += "ENEMY";
    break;
  case TYPE_ENEMY_SHOT:
    res += "ENEMY_SHOT";
    break;
  }
  res += "] ";

  res += "shape[";
  switch (shape_) {
  case SHAPE_CIRCLE:
    res += "CIRCLE";
    break;
  case SHAPE_LINE:
    res += "LINE";
    break;
  }
  res += "] ";

  res += std::format("address[{:08x}] ", (uintptr_t)this);

  res += "obj[";
  if (obj_.expired()) {
    res += "NUL";
  } else {
    auto dxObj = std::dynamic_pointer_cast<DxScriptObjectBase>(obj_.lock());

    if (dxObj == nullptr)
      res += "UNKNOWN";
    else {
      uintptr_t address = (uintptr_t)dxObj.get();
      char *className = (char *)typeid(*this).name();
      res += std::format("ref={}, "
                          "delete={}, active={}, class={}[{:08x}]",
                          dxObj.use_count(), dxObj->IsDeleted() ? "true" : "false",
                          dxObj->IsActive() ? "true" : "false", className, address);
    }
  }
  res += "] ";

  return res;
}