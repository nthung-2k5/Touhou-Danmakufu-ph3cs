--!strict
-- The 3D camera that 3D objects of the world layer are seen through: it orbits a focus point at a radius. The stage puts it back to
-- its defaults when it ends.
--
--     Camera.set(Types.vec3(0, 0, 0), 400, 30, -90)   -- focus, radius, elevation, azimuth
--     Fog.set(400, 1500, 16, 16, 48)
--     while true do
--       Camera.setAzimuthAngle(Camera.getAzimuthAngle() + 0.2)
--       yield()
--     end
local Types = require("@std/core/types")

local Camera = {}

--- Sets everything at once: the focus {x, y, z}, the distance from it, and the two angles in degrees.
function Camera.set(focus: Types.Vec3, radius: number, elevationDegrees: number, azimuthDegrees: number): () end
--- SetCameraFocusX / Y / Z: the point the camera orbits.
function Camera.setFocus(value: Types.Vec3): () end
--- SetCameraRadius: the distance from the focus.
function Camera.setRadius(value: number): () end
--- SetCameraElevationAngle: the angle above the ground plane, in degrees.
function Camera.setElevationAngle(value: number): () end
--- SetCameraAzimuthAngle: the angle around the vertical axis, in degrees.
function Camera.setAzimuthAngle(value: number): () end
--- GetCameraFocusX / Y / Z: the point the camera orbits.
function Camera.getFocus(): Types.Vec3 return nil :: any end
--- GetCameraRadius: the distance from the focus.
function Camera.getRadius(): number return 0 end
--- GetCameraElevationAngle, in degrees.
function Camera.getElevationAngle(): number return 0 end
--- GetCameraAzimuthAngle, in degrees.
function Camera.getAzimuthAngle(): number return 0 end

--- SetCameraMode: Normal (the camera orbits the focus at a radius, the default) or LookAt (it stands at the focus and looks at the point given by setLookAt).
Camera.Mode = { Normal = 0, LookAt = 1 }
--- SetCameraMode: one of Camera.Mode.
function Camera.setMode(mode: number): () end
--- SetCameraPosLookAt: the point a LookAt camera looks at.
function Camera.setLookAt(point: Types.Vec3): () end
--- SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees): turn the camera on the spot, whatever its mode.
function Camera.setYaw(degrees: number): () end
--- SetCameraPitch, in degrees.
function Camera.setPitch(degrees: number): () end
--- SetCameraRoll, in degrees.
function Camera.setRoll(degrees: number): () end
--- GetCameraYaw, in degrees.
function Camera.getYaw(): number return 0 end
--- GetCameraPitch, in degrees.
function Camera.getPitch(): number return 0 end
--- GetCameraRoll, in degrees.
function Camera.getRoll(): number return 0 end
--- SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).
function Camera.setPerspectiveClip(nearPlane: number, farPlane: number): () end
--- GetCameraX / GetCameraY / GetCameraZ: where the camera is now.
function Camera.getPosition(): Types.Vec3 return nil :: any end
--- GetCameraViewMatrix / GetCameraProjectionMatrix / GetCameraViewProjectionMatrix: 16 numbers in the layout of @std/math/matrix (Direct3D's: left-handed, row by row, for row vectors), so they can go straight into its functions.
function Camera.getViewMatrix(): { number } return {} end
--- GetCameraProjectionMatrix, in the layout of @std/math/matrix.
function Camera.getProjectionMatrix(): { number } return {} end
--- GetCameraViewProjectionMatrix: the view matrix times the projection matrix.
function Camera.getViewProjectionMatrix(): { number } return {} end

local Fog = {}
--- SetFogParam: linear fog for 3D objects, from `start` to `finish` (distances from the camera), in the colour red, green, blue (0-255 each).
function Fog.set(start: number, finish: number, red: number, green: number, blue: number): () end
--- SetFogEnable(false): no fog.
function Fog.disable(): () end

--- The 2D camera of the stage frame: it looks at a point of the stage frame, turns by an angle and scales by a ratio, and moves what is drawn on the frame's draw layers that follow it (@std/draw/layers: every one up to effects.top; not hud and hud.top, or layers defined with camera = false). The point is in the frame's own coordinates, the middle of the frame to begin with; the camera starts again, in the middle, not turned and at ratio 1, with every stage.
local Camera2D = {}
--- Get2DCameraX / Get2DCameraY: the point it looks at.
function Camera2D.getFocus(): (number, number) return 0, 0 end
--- Get2DCameraX
function Camera2D.getFocusX(): number return 0 end
--- Get2DCameraY
function Camera2D.getFocusY(): number return 0 end
--- Get2DCameraAngleZ, in degrees.
function Camera2D.getAngleZ(): number return 0 end
--- Get2DCameraRatioX: the scale across.
function Camera2D.getRatioX(): number return 1 end
--- Get2DCameraRatioY: the scale down.
function Camera2D.getRatioY(): number return 1 end
--- Get2DCameraRatio: the smaller of the two ratios.
function Camera2D.getRatio(): number return 1 end
--- Set2DCameraFocusX and Set2DCameraFocusY at once.
function Camera2D.setFocus(x: number, y: number): () end
--- Set2DCameraFocusX
function Camera2D.setFocusX(x: number): () end
--- Set2DCameraFocusY
function Camera2D.setFocusY(y: number): () end
--- Set2DCameraAngleZ: degrees.
function Camera2D.setAngleZ(degrees: number): () end
--- Set2DCameraRatio: both ratios at once (2 shows the frame twice as big).
function Camera2D.setRatio(ratio: number): () end
--- Set2DCameraRatioX: the scale across.
function Camera2D.setRatioX(ratioX: number): () end
--- Set2DCameraRatioY: the scale down.
function Camera2D.setRatioY(ratioY: number): () end
--- Reset2DCamera: back in the middle, not turned, at ratio 1.
function Camera2D.reset(): () end
--- The matrix the camera makes now: 16 numbers in the layout of @std/math/matrix (a point of the frame times it is where it is drawn).
function Camera2D.getMatrix(): { number } return {} end

return { Camera = Camera, Fog = Fog, Camera2D = Camera2D }
