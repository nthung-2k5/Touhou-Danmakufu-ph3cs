#include "Core/Time.hpp"
#include "Stg/StgCollisionDebug.hpp"
#include "Stg/StgEnemy.hpp"
#include "Stg/StgIntersection.hpp"
#include "Stg/StgPlayer.hpp"
#include "Stg/StgShot.hpp"
#include "Stg/StgStageController.hpp"

#include "Graphics/FrameRenderer.hpp"
#include "Graphics/RenderObject.hpp"

#include <chrono>
#include <unordered_set>
#include "Engine.hpp"

//*******************************************************************
// StgIntersectionManager
//*******************************************************************
StgIntersectionManager::StgIntersectionManager() {
  int screenWidth = static_cast<int>(danmakufu::engine().graphics().renderWidth());
  int screenHeight = static_cast<int>(danmakufu::engine().graphics().renderHeight());

  for (size_t iSpace = 0; iSpace < 3; iSpace++) {
    auto spaceRect = rect::fromLTRB(-100.f, -100.f, screenWidth + 100.f, screenHeight + 100.f);
    listSpace_.push_back(std::make_unique<StgIntersectionSpace>(spaceRect));
  }

  bRenderIntersection_ = CollisionDebug::options().showHitboxes;

  // Overridden by StgStageController::Initialize once StgStageInformation exists (relative
  // to GetShotObjectSubLayer()); this is only the pre-stage-start fallback.
  visualizerRenderSubLayer_ = 25;
}

StgIntersectionManager::~StgIntersectionManager() {}

void StgIntersectionManager::Work() {
  listEnemyTargetPoint_ = listEnemyTargetPointNext_;
  listEnemyTargetPointNext_.clear();

  SnapshotHitboxes(); // (not timed: only there while the display is on)

  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  Clock::duration pairing{}, clearing{};
  lastWork_ = {};

  // What is added from here on (nothing, as things are) is not released with this Work()'s targets
  retiring_.swap(retained_);

  for (auto &space : listSpace_) {
    const auto beforePairs = Clock::now();
    const auto &listCheck = space->CreateIntersectionCheckList();
    pairing += Clock::now() - beforePairs;

    for (const auto &targetPair : listCheck) {
      const auto &[targetA, targetB] = targetPair;

      if (targetA == nullptr || targetB == nullptr) continue;

      if (IsIntersected(targetA, targetB)) {
        ++lastWork_.hits;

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

    lastWork_.candidates += listCheck.size();
    lastWork_.targets += space->CountTarget();

    const auto beforeClear = Clock::now();
    space->ClearTarget();
    clearing += Clock::now() - beforeClear;
  }

  const auto beforeRelease = Clock::now();
  retiring_.clear();
  clearing += Clock::now() - beforeRelease;

  using Microseconds = std::chrono::duration<float, std::micro>;
  lastWork_.pairUs = Microseconds(pairing).count();
  lastWork_.clearUs = Microseconds(clearing).count();
  lastWork_.hitUs = Microseconds(Clock::now() - start - pairing - clearing).count();
}

//----------------------------------------------------------------------------------------------------------------------
// The hitbox display: every hit area that was in a list this frame, so exactly what was tested. (Items are not in these
// lists: they are picked up by distance, see StgItemManager::Work.)
//----------------------------------------------------------------------------------------------------------------------
namespace {
struct HitboxStyle {
  int order; // drawn from the lowest up: the player's own areas end on top
  u8color4 color;
};

HitboxStyle hitboxStyle(StgIntersectionTarget *target) {
  switch (target->GetTargetType()) {
  case StgIntersectionTarget::TYPE_ENEMY_SHOT:
    return {0, u8color4{255, 40, 40, 255}};
  case StgIntersectionTarget::TYPE_ENEMY:
    return {1, u8color4{255, 240, 16, 255}};
  case StgIntersectionTarget::TYPE_PLAYER_SHOT:
    return {2, u8color4{48, 112, 255, 255}};
  case StgIntersectionTarget::TYPE_PLAYER_SPELL:
    return {3, u8color4{24, 224, 255, 255}};
  case StgIntersectionTarget::TYPE_PLAYER:
    break;
  }
  auto *player = dynamic_cast<StgIntersectionTarget_Player *>(target);
  if (player && player->IsGraze()) return {4, u8color4{48, 212, 48, 150}};
  return {5, u8color4{64, 255, 64, 255}};
}
} // namespace

void StgIntersectionManager::SnapshotHitboxes() {
  hitboxes_.clear();
  if (!bRenderIntersection_) return;

  Vec<StgIntersectionTarget *> targets;
  for (const auto &space : listSpace_)
    space->AppendTargets(targets);

  // a target in two lists is drawn once, and shapes of one colour stay in the order the lists hold them: sorted by address
  // instead, where they overlap would round differently on every run (and could from one frame to the next)
  std::unordered_set<StgIntersectionTarget *> seen;
  seen.reserve(targets.size());
  std::erase_if(targets, [&seen](StgIntersectionTarget *target) { return !seen.insert(target).second; });
  std::ranges::stable_sort(targets, {}, [](StgIntersectionTarget *target) { return hitboxStyle(target).order; });

  hitboxes_.reserve(targets.size());
  for (StgIntersectionTarget *target : targets) {
    InstanceData instance{};
    instance.color = hitboxStyle(target).color;

    // posEx = centre and corner radius, scaleEx = half extents of the box, angleEx = its axis (see shaders/hitbox.glsl)
    if (auto *circle = dynamic_cast<StgIntersectionTarget_Circle *>(target)) {
      const geometry::Circle &shape = circle->GetCircle();
      instance.posEx = vec4{shape.GetX(), shape.GetY(), 0.f, shape.GetR()};
      instance.angleEx = vec4{1.f, 0.f, 0.f, 0.f};
    } else if (auto *line = dynamic_cast<StgIntersectionTarget_Line *>(target)) {
      const geometry::WidthLine &shape = line->GetLine();
      const vec2 from{shape.GetX1(), shape.GetY1()}, to{shape.GetX2(), shape.GetY2()};
      const float length = glm::length(to - from);
      if (length == 0.f) continue; // covers nothing
      const vec2 centre = (from + to) * 0.5f, axis = (to - from) / length;
      instance.posEx = vec4{centre, 0.f, 0.f};
      instance.scaleEx = vec4{length * 0.5f, std::max(std::abs(shape.GetWidth()), 1.f) * 0.5f, 0.f, 0.f};
      instance.angleEx = vec4{axis, 0.f, 0.f};
    } else if (auto *box = dynamic_cast<StgIntersectionTarget_Box *>(target)) {
      const geometry::RoundedBox &shape = box->GetBox();
      instance.posEx = vec4{shape.GetCenter(), 0.f, shape.GetRadius()};
      instance.scaleEx = vec4{shape.GetHalf(), 0.f, 0.f};
      instance.angleEx = vec4{shape.GetAxis(), 0.f, 0.f};
    } else {
      continue;
    }
    hitboxes_.push_back(instance);
  }
}

void StgIntersectionManager::RenderVisualizer() {
  if (!bRenderIntersection_ || hitboxes_.empty()) return;

  if (!hitboxList_) {
    hitboxList_ = std::make_unique<danmakufu::ParticleList2D>();
    hitboxList_->destinationRect(rect{-1.f, -1.f, 2.f, 2.f}); // the square the shader stretches over each shape
    hitboxList_->material.shader = danmakufu::ShaderManager::instance().builtin("hitbox");
    hitboxList_->layer = RenderLayer::World;
  }

  // the list forgets its instances once drawn, so they are handed over for every draw
  for (const InstanceData &instance : hitboxes_)
    hitboxList_->addInstance(instance);

  hitboxList_->subLayer = visualizerRenderSubLayer_;
  engine().frameRenderer().layers().enqueue(*hitboxList_);
}

void StgIntersectionManager::AddTarget(const Rc<StgIntersectionTarget> &target) {
  if (target != nullptr && Route(target.get())) retained_.push_back(target);
}

bool StgIntersectionManager::Route(StgIntersectionTarget *target) {
  bool entered = false;

  const StgIntersectionTarget::Type type = target->GetTargetType();
  switch (type) {
  case StgIntersectionTarget::TYPE_PLAYER: {
    entered = listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetA(target);
    break;
  }
  case StgIntersectionTarget::TYPE_PLAYER_SHOT:
  case StgIntersectionTarget::TYPE_PLAYER_SPELL: {
    entered = listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetA(target);
    if (auto obj = target->GetObject().lock()) {
      bool bEraseShot = false;

      if (type == StgIntersectionTarget::TYPE_PLAYER_SHOT) {
        StgShotObject *shot = (StgShotObject *)obj.get();
        if (shot) bEraseShot = shot->IsEraseShot();
      } else if (type == StgIntersectionTarget::TYPE_PLAYER_SPELL) {
        StgPlayerSpellObject *spell = (StgPlayerSpellObject *)obj.get();
        if (spell) bEraseShot = spell->IsEraseShot();
      }

      if (bEraseShot) entered |= listSpace_[SPACE_PLAYERSHOT_ENEMYSHOT]->RegistTargetA(target);
    }
    break;
  }
  case StgIntersectionTarget::TYPE_ENEMY: {
    if (!target->GetObject().expired()) {
      entered = listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target);
      entered |= listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetB(target);
      AddEnemyTargetPoint(target);
    }
    break;
  }
  case StgIntersectionTarget::TYPE_ENEMY_SHOT: {
    entered = listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target);
    entered |= listSpace_[SPACE_PLAYERSHOT_ENEMYSHOT]->RegistTargetB(target);
    break;
  }
  }
  return entered;
}

// Where homing shots and scripts find enemies: the centres of their circles and boxes
void StgIntersectionManager::AddEnemyTargetPoint(StgIntersectionTarget *target) {
  vec2 centre;
  switch (target->GetShape()) {
  case StgIntersectionTarget::SHAPE_CIRCLE: {
    const geometry::Circle &circle = static_cast<StgIntersectionTarget_Circle *>(target)->GetCircle();
    centre = vec2{circle.GetX(), circle.GetY()};
    break;
  }
  case StgIntersectionTarget::SHAPE_BOX:
    centre = static_cast<StgIntersectionTarget_Box *>(target)->GetBox().GetCenter();
    break;
  default:
    return;
  }

  auto objEnemy = std::dynamic_pointer_cast<StgEnemyObject>(target->GetObject().lock());
  if (!objEnemy) return;

  ivec2 pos = {(int)centre.x, (int)centre.y};
  StgIntersectionTargetPoint tp;
  tp.SetObjectRef(objEnemy);
  tp.SetPoint(pos);
  listEnemyTargetPointNext_.push_back(tp);
}

void StgIntersectionManager::AddEnemyTargetToShot(const Rc<StgIntersectionTarget> &target) {
  if (target->GetTargetType() != StgIntersectionTarget::TYPE_ENEMY) return;

  if (listSpace_[SPACE_PLAYERSHOT_ENEMY]->RegistTargetB(target.get())) retained_.push_back(target);
  AddEnemyTargetPoint(target.get());
}

void StgIntersectionManager::AddEnemyTargetToPlayer(const Rc<StgIntersectionTarget> &target) {
  if (target->GetTargetType() != StgIntersectionTarget::TYPE_ENEMY) return;

  if (listSpace_[SPACE_PLAYER_ENEMY]->RegistTargetB(target.get())) retained_.push_back(target);
}

bool StgIntersectionManager::IsIntersected(StgIntersectionTarget *p1, StgIntersectionTarget *p2) {
  if (p1 == nullptr || p2 == nullptr) return false;

  // the shape tag says what a target is (each class sets its own), so no dynamic_cast is needed
  const auto circle = [](StgIntersectionTarget *p) { return &static_cast<StgIntersectionTarget_Circle *>(p)->GetCircle(); };
  const auto line = [](StgIntersectionTarget *p) { return &static_cast<StgIntersectionTarget_Line *>(p)->GetLine(); };
  const auto box = [](StgIntersectionTarget *p) { return &static_cast<StgIntersectionTarget_Box *>(p)->GetBox(); };

  // in the order of the tags (circle, line, box), so each pair of shapes is written once
  if (p1->GetShape() > p2->GetShape()) std::swap(p1, p2);

  switch (p1->GetShape()) {
  case StgIntersectionTarget::SHAPE_CIRCLE:
    switch (p2->GetShape()) {
    case StgIntersectionTarget::SHAPE_CIRCLE:
      return geometry::Intersect::Circle_Circle(circle(p1), circle(p2));
    case StgIntersectionTarget::SHAPE_LINE:
      return geometry::Intersect::Circle_LineW(circle(p1), line(p2));
    case StgIntersectionTarget::SHAPE_BOX:
      return geometry::Intersect::Circle_Box(circle(p1), box(p2));
    }
    break;
  case StgIntersectionTarget::SHAPE_LINE:
    if (p2->GetShape() == StgIntersectionTarget::SHAPE_LINE) return geometry::Intersect::LineW_LineW(line(p1), line(p2));
    return geometry::Intersect::Box_LineW(box(p2), line(p1));
  case StgIntersectionTarget::SHAPE_BOX:
    return geometry::Intersect::Box_Box(box(p1), box(p2));
  }
  return false;
}

//*******************************************************************
// StgIntersectionSpace
//*******************************************************************
StgIntersectionSpace::StgIntersectionSpace(rect spaceRect) : spaceRect_(spaceRect) {}

bool StgIntersectionSpace::RegistTarget(ListTarget &list, StgIntersectionTarget *target) {
  const rect &box = target->GetIntersectionSpaceRect();
  if (!spaceRect_.intersects(box)) return false;
  list.push_back({box, target});
  return true;
}

void StgIntersectionSpace::AppendTargets(Vec<StgIntersectionTarget *> &out) const {
  for (const ListTarget *list : {&pairTargetList_.first, &pairTargetList_.second}) {
    for (const Entry &entry : *list)
      out.push_back(entry.target);
  }
}

void StgIntersectionSpace::ClearTarget() {
  pairTargetList_.first.clear();
  pairTargetList_.second.clear();
}

const Vec<StgIntersectionSpace::TargetCheckListPair> &StgIntersectionSpace::CreateIntersectionCheckList() {
  const ListTarget &listA = pairTargetList_.first;
  const ListTarget &listB = pairTargetList_.second;

  candidates_.clear();
  const auto check = [this](const Entry &a, const Entry &b) {
    if (a.box.intersects(b.box)) candidates_.push_back({a.target, b.target});
  };

  if (listA.size() >= listB.size()) {
    for (const Entry &a : listA)
      for (const Entry &b : listB)
        check(a, b);
  } else {
    for (const Entry &b : listB)
      for (const Entry &a : listA)
        check(a, b);
  }

  return candidates_;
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

void StgIntersectionObject::AddIntersectionRelativeTarget(Rc<StgIntersectionTarget> target, const HitRoute route) {
  IntersectionRelativeTarget newTarget;
  newTarget.route = route;
  {
    geometry::Shape *pOrgShape = nullptr;
    switch (target->GetShape()) {
    case StgIntersectionTarget::SHAPE_CIRCLE:
      if (StgIntersectionTarget_Circle *pTarget = dynamic_cast<StgIntersectionTarget_Circle *>(target.get()))
        pOrgShape = new geometry::Circle(pTarget->GetCircle());
      break;
    case StgIntersectionTarget::SHAPE_LINE:
      if (StgIntersectionTarget_Line *pTarget = dynamic_cast<StgIntersectionTarget_Line *>(target.get()))
        pOrgShape = new geometry::WidthLine(pTarget->GetLine());
      break;
    case StgIntersectionTarget::SHAPE_BOX:
      if (StgIntersectionTarget_Box *pTarget = dynamic_cast<StgIntersectionTarget_Box *>(target.get()))
        pOrgShape = new geometry::RoundedBox(pTarget->GetBox());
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
    const geometry::Shape *pShapeOrg = iTargetList.orgShape;
    const rect &pRectOrg = iTargetList.orgIntersectionRect;
    StgIntersectionTarget *targetRel = iTargetList.relTarget.get();

    StgIntersectionTarget::Shape shape = targetRel->GetShape();
    if (shape == StgIntersectionTarget::SHAPE_CIRCLE) {
      const geometry::Circle *pCircleOrg = dynamic_cast<const geometry::Circle *>(pShapeOrg);
      geometry::Circle &shapeRel = dynamic_cast<StgIntersectionTarget_Circle *>(targetRel)->GetCircle();

      shapeRel.SetX(pCircleOrg->GetX() + posX);
      shapeRel.SetY(pCircleOrg->GetY() + posY);
    } else if (shape == StgIntersectionTarget::SHAPE_LINE) {
      const geometry::WidthLine *pLineOrg = dynamic_cast<const geometry::WidthLine *>(pShapeOrg);
      geometry::WidthLine &shapeRel = dynamic_cast<StgIntersectionTarget_Line *>(targetRel)->GetLine();

      shapeRel.SetX1(pLineOrg->GetX1() + posX);
      shapeRel.SetY1(pLineOrg->GetY1() + posY);
      shapeRel.SetX2(pLineOrg->GetX2() + posX);
      shapeRel.SetY2(pLineOrg->GetY2() + posY);
    } else if (shape == StgIntersectionTarget::SHAPE_BOX) {
      const geometry::RoundedBox *pBoxOrg = dynamic_cast<const geometry::RoundedBox *>(pShapeOrg);
      geometry::RoundedBox &shapeRel = dynamic_cast<StgIntersectionTarget_Box *>(targetRel)->GetBox();

      shapeRel.SetCenter(pBoxOrg->GetCenter() + vec2{posX, posY});
    } else
      continue;

    targetRel->SetIntersectionSpace(
        rect::fromLTRB(pRectOrg.left() + posX, pRectOrg.top() + posY, pRectOrg.right() + posX, pRectOrg.bottom() + posY));
  }
}

void StgIntersectionObject::RegistIntersectionRelativeTarget(StgIntersectionManager *manager) {
  for (auto &iTargetList : listRelativeTarget_) {
    if (!iTargetList.orgShape) continue;
    switch (iTargetList.route) {
    case HitRoute::Both:
      manager->AddTarget(iTargetList.relTarget);
      break;
    case HitRoute::ToShot:
      manager->AddEnemyTargetToShot(iTargetList.relTarget);
      break;
    case HitRoute::ToPlayer:
      manager->AddEnemyTargetToPlayer(iTargetList.relTarget);
      break;
    }
  }
}

int StgIntersectionObject::GetDxScriptObjectID() {
  int res = script::ID_INVALID;
  script::ObjectBase *objBase = dynamic_cast<script::ObjectBase *>(this);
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
  case SHAPE_BOX:
    res += "BOX";
    break;
  }
  res += "] ";

  res += std::format("address[{:08x}] ", (uintptr_t)this);

  res += "obj[";
  if (obj_.expired()) {
    res += "NUL";
  } else {
    auto dxObj = std::dynamic_pointer_cast<script::ObjectBase>(obj_.lock());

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