-- The 3D camera that 3D objects of the world layer are seen through (SetCameraFocusX/Y/Z, SetCameraRadius, SetCameraElevationAngle
-- and SetCameraAzimuthAngle): it orbits a focus point at a radius. The stage puts it back to its defaults when it ends.
local Types = require("@std/types")

local Camera = {}

local focus = Types.vec3(0, 0, 0)
local radius = 500
local elevation = 45
local azimuth = 15

local function apply()
  native.Dnh_Camera_Set(focus.x, focus.y, focus.z, radius, elevation, azimuth)
end

-- Sets everything at once: the focus {x, y, z}, the distance from it, and the two angles in degrees.
function Camera.set(newFocus, newRadius, elevationDegrees, azimuthDegrees)
  focus, radius, elevation, azimuth = newFocus, newRadius, elevationDegrees, azimuthDegrees
  apply()
end

function Camera.setFocus(value) focus = value apply() end
function Camera.setRadius(value) radius = value apply() end
function Camera.setElevationAngle(value) elevation = value apply() end
function Camera.setAzimuthAngle(value) azimuth = value apply() end

function Camera.getFocus() return focus end
function Camera.getRadius() return radius end
function Camera.getElevationAngle() return elevation end
function Camera.getAzimuthAngle() return azimuth end

-- SetCameraMode: Normal (the camera orbits the focus at a radius, the default) or LookAt (it stands at the focus and looks at the
-- point given by setLookAt).
Camera.Mode = { Normal = 0, LookAt = 1 }
function Camera.setMode(mode) native.Dnh_Camera_SetMode(mode) end

-- SetCameraPosLookAt: the point a LookAt camera looks at.
function Camera.setLookAt(point) native.Dnh_Camera_SetLookAt(point.x, point.y, point.z or 0) end

-- SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees): turn the camera on the spot, whatever its mode.
function Camera.setYaw(degrees) native.Dnh_Camera_SetYaw(degrees) end
function Camera.setPitch(degrees) native.Dnh_Camera_SetPitch(degrees) end
function Camera.setRoll(degrees) native.Dnh_Camera_SetRoll(degrees) end

function Camera.getYaw() return (select(2, native.Dnh_Camera_GetAngles())) end
function Camera.getPitch() return (select(3, native.Dnh_Camera_GetAngles())) end
function Camera.getRoll() return (select(4, native.Dnh_Camera_GetAngles())) end

-- SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).
function Camera.setPerspectiveClip(nearPlane, farPlane) native.Dnh_Camera_SetPerspectiveClip(nearPlane, farPlane) end

-- GetCameraX / GetCameraY / GetCameraZ: where the camera is now, as {x, y, z}.
function Camera.getPosition()
  local _, x, y, z = native.Dnh_Camera_GetPosition()
  return Types.vec3(x, y, z)
end

-- GetCameraViewMatrix / GetCameraProjectionMatrix / GetCameraViewProjectionMatrix: 16 numbers in the layout of @std/matrix (Direct3D's:
-- left-handed, row by row, for row vectors), so they can go straight into its functions.
local function matrix(which)
  local result = { native.Dnh_Camera_GetMatrix(which) }
  table.remove(result, 1)
  return result
end
function Camera.getViewMatrix() return matrix(0) end
function Camera.getProjectionMatrix() return matrix(1) end
function Camera.getViewProjectionMatrix() return matrix(2) end

-- Linear fog for 3D objects: the colour fades in between `start` and `finish` (SetFogParam).
local Fog = {}

function Fog.set(start, finish, red, green, blue) native.Dnh_Fog_Set(1, start, finish, red, green, blue) end
function Fog.disable() native.Dnh_Fog_Set(0, 0, 1, 0, 0, 0) end

-- The 2D camera of the stage frame (Set2DCameraFocusX/Y, Set2DCameraAngleZ, Set2DCameraRatio/X/Y, Reset2DCamera and their Get...): it looks at a
-- point of the stage frame, turns by an angle and scales by a ratio, and moves everything drawn in the frame - the world layer - up to
-- renderPriority 0.69 (Camera2D.FOCUS_PERMIT_RENDER_PRIORITY, 69 in hundredths); what is drawn above that, like the HUD, stays where it is. The point is in the frame's
-- own coordinates, the middle of the frame to begin with; the camera starts again, in the middle, not turned and at ratio 1, with every stage.
local Camera2D = {}

-- The highest world render priority the 2D camera works on (GetCameraFocusPermitPriorityI).
Camera2D.FOCUS_PERMIT_RENDER_PRIORITY = 69

local function state()
  local _, focusX, focusY, angle, ratioX, ratioY = native.Dnh_Camera2D_Get()
  return focusX, focusY, angle, ratioX, ratioY
end

function Camera2D.getFocus()
  local x, y = state()
  return x, y
end

function Camera2D.getFocusX() return (select(1, state())) end
function Camera2D.getFocusY() return (select(2, state())) end
function Camera2D.getAngleZ() return (select(3, state())) end
function Camera2D.getRatioX() return (select(4, state())) end
function Camera2D.getRatioY() return (select(5, state())) end

-- Get2DCameraRatio: the smaller of the two ratios.
function Camera2D.getRatio()
  local _, _, _, ratioX, ratioY = state()
  return math.min(ratioX, ratioY)
end

function Camera2D.setFocus(x, y)
  local _, _, angle, ratioX, ratioY = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratioX, ratioY)
end

function Camera2D.setFocusX(x)
  local _, y, angle, ratioX, ratioY = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratioX, ratioY)
end

function Camera2D.setFocusY(y)
  local x, _, angle, ratioX, ratioY = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratioX, ratioY)
end

-- Set2DCameraAngleZ: degrees.
function Camera2D.setAngleZ(degrees)
  local x, y, _, ratioX, ratioY = state()
  native.Dnh_Camera2D_Set(x, y, degrees, ratioX, ratioY)
end

-- Set2DCameraRatio: both ratios at once (2 shows the frame twice as big).
function Camera2D.setRatio(ratio)
  local x, y, angle = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratio, ratio)
end

function Camera2D.setRatioX(ratioX)
  local x, y, angle, _, ratioY = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratioX, ratioY)
end

function Camera2D.setRatioY(ratioY)
  local x, y, angle, ratioX = state()
  native.Dnh_Camera2D_Set(x, y, angle, ratioX, ratioY)
end

-- Reset2DCamera: back in the middle, not turned, at ratio 1.
function Camera2D.reset() native.Dnh_Camera2D_Reset() end

-- The matrix the camera makes now: 16 numbers in the layout of @std/matrix (a point of the frame times it is where it is drawn).
function Camera2D.getMatrix()
  local result = { native.Dnh_Camera2D_GetMatrix() }
  table.remove(result, 1)
  return result
end

return { Camera = Camera, Fog = Fog, Camera2D = Camera2D }
