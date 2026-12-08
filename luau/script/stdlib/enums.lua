-- The numbers the engine's interface uses, by name. They mirror the native enums, so a value here is a value there.
local Enums = {}

Enums.BlendMode = { None = 0, Alpha = 1, AddRgb = 2, AddArgb = 3, Multiply = 4, Subtract = 5, Shadow = 6, InvDestRgb = 7, AlphaInv = 8 }

Enums.RenderLayer = { Background = 0, World = 1, Stage = 2 }

Enums.CullMode = { None = 0, Clockwise = 1, CounterClockwise = 2 }

Enums.TextBorderType = { None = 0, Full = 1, Shadow = 2 }

-- One set of values for both alignments: Left/Right/Center horizontally, Top/Bottom/Center vertically
Enums.TextAlignment = { Left = 0, Right = 1, Center = 2, Top = 3, Bottom = 4 }

Enums.PrimitiveType = { LineList = 0, LineStrip = 1, TriangleList = 2, TriangleStrip = 3 }

-- The easing of Stage objects' moveTo
Enums.LerpType = {
  Linear = 0, Smooth = 1, Smoother = 2, Accelerate = 3, Decelerate = 4, CubicIn = 5, CubicOut = 6, SineIn = 7, SineOut = 8,
}

Enums.ShotOwner = { Player = 0, Enemy = 1, Both = 2 } -- Both only for Shot.deleteInCircle

Enums.ShotDeleteType = { All = 0, ShotOnly = 1, Child = 2 } -- ShotOnly keeps lasers

Enums.ShotDeleteEffect = { Immediate = 0, Fade = 1, ConvertToItem = 2 }

-- The kinds of item (the item type the item events report; the numbers are the engine's, so User items are the ones of an item
-- data sheet and the rest are the built-in ones)
Enums.ItemType = {
  OneUp = -65536, OneUpSmall = -65535, Spell = -65534, SpellSmall = -65533, Power = -65532, PowerSmall = -65531,
  Point = -65530, PointSmall = -65529, ScoreText = -65528, Bonus = -65527, User = 0,
}

-- How an item moves (Item.moveType, ObjItem_SetDefinedMovePatternA1): not at all by itself (None), to a point (ToPosition), falling
-- (Down, the default), to the player (ToPlayer), or floating up as score text (ScoreText)
Enums.ItemMoveType = { None = 0, ToPosition = 1, Down = 2, ToPlayer = 3, ScoreText = 4 }

-- Which kinds of collection send an item to the player (Item.autoCollect, ObjItem_SetAutoCollectEnableFlags); add them up
Enums.ItemAutoCollect = { None = 0, CollectAll = 1, PlayerScope = 2, CollectionLine = 4, InCircle = 8, All = 15 }

-- Why an item set off to the player (the collectType of Events.itemCollect) or stopped (the cancelType of Events.itemCancel)
Enums.ItemCollectType = { PlayerScope = 0, CollectionLine = 1, InCircle = 2, Single = 3, CollectAll = 4 }
Enums.ItemCancelType = { PlayerDead = 0, Single = 1, CancelAll = 2 }

-- The file formats a picture can be saved in (Texture.save, System.saveSnapshot)
Enums.ImageFormat = { Png = 0, Bmp = 1, Jpg = 2 }

-- How an object moves by now (StgObject.movementType): by a heading and a speed (Angle), by a velocity along each axis (XY), by one
-- turned by an angle (XYWithAngle), towards a point (Line), as an item does (Item), or in no way yet (None)
Enums.MovePatternType = { Other = -1, None = 0, Angle = 1, XY = 2, XYWithAngle = 3, Line = 4, Item = 5 }

-- The kind of an object (Obj_GetType): what the object's objectType says
Enums.ObjectType = {
  Base = 0, Primitive2D = 1, Sprite2D = 2, SpriteList2D = 3, Primitive3D = 4, Sprite3D = 5, Trajectory3D = 6, ParticleList2D = 7,
  ParticleList3D = 8, Shader = 9, Mesh = 10, Text = 11, Sound = 12, FileText = 13, FileBinary = 14,
  Player = 128, SpellManage = 129, Spell = 130, Enemy = 131, EnemyBoss = 132, EnemyBossScene = 133, Shot = 134, LooseLaser = 135,
  StraightLaser = 136, CurveLaser = 137, ShotPattern = 138, Item = 139, Invalid = 255,
}

-- How a picture is sampled (setTextureFilter)
Enums.TextureFilter = { None = 0, Point = 1, Linear = 2, Anisotropic = 3 }

Enums.KeyState = { Free = 0, Push = 1, Pull = 2, Hold = 3 }

Enums.VirtualKey = {
  Left = 0, Right = 1, Up = 2, Down = 3, Ok = 4, Cancel = 5, Shot = 6, Bomb = 7, SlowMove = 8, User1 = 9, User2 = 10, Pause = 11,
  -- Where the keys a script makes up start (Input.addVirtualKey): 256 and up for a stage's, 512 and up for a player's
  FirstStageKey = 256, FirstPlayerKey = 512,
}

-- Keyboard keys for Input.keyState, AddVirtualKey and SetSkipModeKey: the USB HID scancodes (the key by its place on the keyboard,
-- whatever the layout), so Enums.Key.A is the key that is A on a US layout.
Enums.Key = {
  A = 4, B = 5, C = 6, D = 7, E = 8, F = 9, G = 10, H = 11,
  I = 12, J = 13, K = 14, L = 15, M = 16, N = 17, O = 18, P = 19,
  Q = 20, R = 21, S = 22, T = 23, U = 24, V = 25, W = 26, X = 27,
  Y = 28, Z = 29, Num1 = 30, Num2 = 31, Num3 = 32, Num4 = 33, Num5 = 34, Num6 = 35,
  Num7 = 36, Num8 = 37, Num9 = 38, Num0 = 39, Return = 40, Escape = 41, Backspace = 42, Tab = 43,
  Space = 44, Minus = 45, Equals = 46, LeftBracket = 47, RightBracket = 48, Backslash = 49, Semicolon = 51, Apostrophe = 52,
  Grave = 53, Comma = 54, Period = 55, Slash = 56, CapsLock = 57, F1 = 58, F2 = 59, F3 = 60,
  F4 = 61, F5 = 62, F6 = 63, F7 = 64, F8 = 65, F9 = 66, F10 = 67, F11 = 68,
  F12 = 69, PrintScreen = 70, ScrollLock = 71, Pause = 72, Insert = 73, Home = 74, PageUp = 75, Delete = 76,
  End = 77, PageDown = 78, Right = 79, Left = 80, Down = 81, Up = 82, NumLock = 83, NumpadDivide = 84,
  NumpadMultiply = 85, NumpadMinus = 86, NumpadPlus = 87, NumpadEnter = 88, Numpad1 = 89, Numpad2 = 90, Numpad3 = 91, Numpad4 = 92,
  Numpad5 = 93, Numpad6 = 94, Numpad7 = 95, Numpad8 = 96, Numpad9 = 97, Numpad0 = 98, NumpadPeriod = 99, LeftCtrl = 224,
  LeftShift = 225, LeftAlt = 226, LeftGui = 227, RightCtrl = 228, RightShift = 229, RightAlt = 230, RightGui = 231,
}

-- The buttons of a gamepad for Input.addVirtualKey (South is the bottom button: A on an Xbox pad, Cross on a PlayStation one)
Enums.GamepadButton = {
  South = 0, East = 1, West = 2, North = 3, Back = 4,
  Guide = 5, Start = 6, LeftStick = 7, RightStick = 8, LeftShoulder = 9,
  RightShoulder = 10, DpadUp = 11, DpadDown = 12, DpadLeft = 13, DpadRight = 14,
}

Enums.MouseButton = { Left = 0, Right = 1, Middle = 2, X1 = 3, X2 = 4 }

Enums.PlayerState = { Normal = 0, Hit = 1, Down = 2, End = 3 }

-- How a stage ended: still going, the script finished (or closed the stage) with the player alive, the player ran out of lives, or it
-- was ended from outside (terminate)
Enums.StageResult = { Running = 0, Cleared = 1, PlayerDown = 2, BrokenOff = 3 }

-- What happened on the stage (the `kind` of an event the framework fires as a signal of @std/events)
Enums.StageEvent = {
  ShotDeleteImmediate = 1, ShotDeleteFade = 2, ShotDeleteToItem = 3, PlayerShotDeleted = 4, Graze = 5, PlayerHit = 6,
  PlayerShootdown = 7, PlayerRebirth = 8, PlayerSpell = 9, ItemGet = 10, ItemCollect = 11, ItemCancel = 12,
}

return Enums
