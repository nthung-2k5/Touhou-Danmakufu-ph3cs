--!strict
-- The stage-side API added with the shot, player, enemy, item and system natives, as a script uses it (checked against the typed stubs by the luau_types test).
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Item = require("@std/game/item")
local Enemy = require("@std/game/enemy")
local Collider = require("@std/game/collider")
local Player = require("@std/game/player")
local Stage = require("@std/game/stage")
local Enums = require("@std/core/enums")
local DS = require("@std/bullets/ds")
local System = require("@std/engine/system")
local StgObject = require("@std/game/stgobject")
local CameraModule = require("@std/draw/camera")

local function report(...) print("SMOKE", ...) end

return {
  mainLoop = function()
    task.wait(10)
    local p = Player.current()
    report("player", p.canShoot, p.canBomb, p.isWaitingLastSpell, p.isSpellActive, p.itemCollectLine, p:getSpeed())
    report("clip", p:getClip())
    p.itemScope = 30
    p.grazeWhileInvincible = true
    p.eraseShotsOnHit = false
    p.stateEndEnabled = true
    p.shootdownEvent = true
    p.forbidShot = false
    p.forbidSpell = false
    p.itemCollectLine = 120
    report("collect line", p.itemCollectLine)

    local e = Enemy.create(false)
    e.life = 100
    e:collider { both = Collider.circle(16) }
    e.x, e.y = 192, 100
    e.deleteFrame = 500
    e.maximumDamage = 20
    e:addLifeEx(-5)
    e:setDamageRateByShot(1, 0.5)
    e.positionFetching = true
    report("enemy life", e.life, "enemies", #Enemy.all())

    local shots = {}
    for i = 1, 12 do
      local s = Shot.fireOne(192, 100, { style = DS.BALL_M_RED, delay = 20, motion = Motion.linear{ speed = 2, angle = i * 30 } })
      if not s.isDeleted then
        s.delay = 12
        s.graphic = DS.BALL_M_BLUE
        s.owner = Enums.ShotOwner.Enemy
        s.spellFactor = true
        s.itemChange = true
        s.positionRounding = true
        s.angleRounding = 15
        s.fixedAngle = true
        s.spin = 5
        s:setHitScale(1.5)
        s.grazeInvalidFrame = 5
        s.grazeFrame = 2
        s.enemyHitInterval = 3
        s.delayMotion = true
        s.delaySpin = 2
        s.delayGraphic = DS.BALL_M_BLUE
        s.delayBlend = Enums.BlendMode.AddRgb
        s:setDelayScale(2, 0.5, 10)
        s:setDelayAlpha(1, 0.2, 10)
        s:setDelayMode(1, Enums.LerpType.Accelerate, Enums.LerpType.Decelerate)
        s:setDelayColor(0xFFFF0000)
        s.delayColoring = true
        s.delayScaling = true
        s.penetrateShots = true
        s.spellResist = true
        shots[#shots + 1] = s
      end
    end
    report("shots", #shots, #Shot.all(), #Shot.all(Enums.ShotOwner.Player), shots[1].delay, shots[1].spellResist, shots[1].isGrazeValid)
    task.wait(5)
    shots[1]:fadeDelete()
    shots[2]:toItem()
    shots[3].deleteFrame = 20
    shots[3].deleteEffect = Enums.ShotDeleteEffect.Fade
    shots[4].deleteFrame = 25
    shots[4].deleteEffect = Enums.ShotDeleteEffect.ConvertToItem

    Item.create(Enums.ItemType.Power, 192, 150, 100)
    Item.create(Enums.ItemType.Point, 200, 150, 100)
    Item.create(Enums.ItemType.Spell, 300, 300, 0)
    report("items", #Item.all(), #Item.inCircle(192, 150, 50), #Item.inCircle(192, 150, 50, Enums.ItemType.Power))
    Item.collectInCircle(192, 150, 60)
    task.wait(5)
    Item.cancelCollect()
    Item.collectAll()
    Item.setDeleteClip(32, 32, 32, 32)
    Stage.setBonusItem(Enums.ItemType.PointSmall)
    Enemy.setDeleteClip(48, 48, 48, 48)

    report("system", System.renderSize())
    report("system", System.windowSize())
    report("system", System.isFullscreen(), System.isWindowFocused(), System.isFastMode(), System.updateFps(), System.renderFps(),
      Stage.currentFrame(), System.timeMilliseconds() > 0, #System.dateTime())


    -- what touches what (the ObjCol functions)
    local touched = e:intersectedShots(Enums.ShotOwner.Player)
    print(e.isIntersected, e.intersectedCount, #e:intersectedEnemies(), #touched, shots[1]:intersects(e), shots[1]:intersectsAll(e))

    -- a curve laser's nodes
    local laser = Shot.createCurveLaser(100, 100, 3, 0, 20, 12, DS.BEAM_RED, 0)
    if laser then
      laser.tipDecrement = 0.5
      laser.tipCapping = true
      local head = laser:getNode(1)
      if head then laser:setNode(2, head.x, head.y, head.angle, 0xFF00FF00, head.widthScale) end
      laser:addNode(10, 20, 90)
      laser:setNodePosition(1, 5, 5)
      laser:setNodeAngle(1, 45)
      laser:setNodeWidthScale(1, 0.5)
      laser:setNodeColor(1, 0xFFFF0000)
      print(laser:nodeCount(), #laser:nodes())
    end


    -- the cameras
    local Camera, Camera2D = CameraModule.Camera, CameraModule.Camera2D
    Camera.setMode(Camera.Mode.LookAt)
    Camera.setLookAt({ x = 0, y = 0, z = 100 })
    Camera.setYaw(10)
    Camera.setPerspectiveClip(5, 900)
    local eye = Camera.getPosition()
    print(eye.x, Camera.getYaw(), #Camera.getViewMatrix(), #Camera.getProjectionMatrix(), #Camera.getViewProjectionMatrix())
    Camera2D.setFocus(100, 100)
    Camera2D.setRatio(1.5)
    Camera2D.setAngleZ(10)
    local focusX, focusY = Camera2D.getFocus()
    print(focusX, focusY, Camera2D.getRatio(), Camera2D.getAngleZ(), #Camera2D.getMatrix())
    Camera2D.reset()

    -- movement (the ObjMove functions)
    local mover = Enemy.create(false)
    mover:setSpeedXY(2, 1)
    mover.acceleration = 0.1
    mover.maxSpeed = 4
    mover.angularVelocity = 3
    local wait = mover:move(Motion.accel{ speed = 1, angle = 0, accel = 0.1, max = StgObject.UNCAPPED }
      :after(20, Motion.change{ angle = 45, spin = 1 })
      :after(30, Motion.linear{ speed = 2, aim = true }))
    report("move waits", wait)
    task.wait(mover:moveTo(100, 100, 20, Enums.LerpType.Smooth))
    mover:moveToAtSpeed(50, 50, 2)
    mover:moveToWeighted(60, 60, 0.1, 5)
    mover.processMovement = false
    print(mover.speedX, mover.speedY, mover.processMovement)
    task.wait(60)
    report("after", #Shot.all(), #Item.all(), #Enemy.all(), p.life)

    p:setRebirthPosition(192, 400)
    p.downStateFrame = 10
    p:kill()
    task.wait(120)
    report("killed", Player.current().life, Player.current().state)
    Stage.closeStage()
  end,
}
