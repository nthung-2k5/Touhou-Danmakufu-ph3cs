--!strict
-- The 3D camera that 3D objects of the world layer are seen through: it orbits a focus point at a radius. The stage puts it back to
-- its defaults when it ends.
local Types = require("@std/types")

local Camera = {}

--- Sets everything at once: the focus {x, y, z}, the distance from it, and the two angles in degrees.
function Camera.set(focus: Types.Vec3, radius: number, elevationDegrees: number, azimuthDegrees: number): () end
function Camera.setFocus(value: Types.Vec3): () end
function Camera.setRadius(value: number): () end
function Camera.setElevationAngle(value: number): () end
function Camera.setAzimuthAngle(value: number): () end
function Camera.getFocus(): Types.Vec3 return nil :: any end
function Camera.getRadius(): number return 0 end
function Camera.getElevationAngle(): number return 0 end
function Camera.getAzimuthAngle(): number return 0 end

--- Linear fog for 3D objects: the colour fades in between `start` and `finish`.
--- SetCameraMode: Normal (the camera orbits the focus at a radius, the default) or LookAt (it stands at the focus and looks at the point given by setLookAt).
Camera.Mode = { Normal = 0, LookAt = 1 }
function Camera.setMode(mode: number): () end
--- SetCameraPosLookAt: the point a LookAt camera looks at.
function Camera.setLookAt(point: Types.Vec3): () end
--- SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees): turn the camera on the spot, whatever its mode.
function Camera.setYaw(degrees: number): () end
function Camera.setPitch(degrees: number): () end
function Camera.setRoll(degrees: number): () end
function Camera.getYaw(): number return 0 end
function Camera.getPitch(): number return 0 end
function Camera.getRoll(): number return 0 end
--- SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).
function Camera.setPerspectiveClip(nearPlane: number, farPlane: number): () end
--- GetCameraX / GetCameraY / GetCameraZ: where the camera is now.
function Camera.getPosition(): Types.Vec3 return nil :: any end
--- GetCameraViewMatrix / GetCameraProjectionMatrix / GetCameraViewProjectionMatrix: 16 numbers in the layout of @std/matrix (Direct3D's: left-handed, row by row, for row vectors), so they can go straight into its functions.
function Camera.getViewMatrix(): { number } return {} end
function Camera.getProjectionMatrix(): { number } return {} end
function Camera.getViewProjectionMatrix(): { number } return {} end

local Fog = {}
function Fog.set(start: number, finish: number, red: number, green: number, blue: number): () end
function Fog.disable(): () end

--- The 2D camera of the stage frame: it looks at a point of the stage frame, turns by an angle and scales by a ratio, and moves everything drawn in the frame - the world layer - up to renderPriority 0.69 (FOCUS_PERMIT_RENDER_PRIORITY, 69 in hundredths); what is drawn above that, like the HUD, stays where it is. The point is in the frame's own coordinates, the middle of the frame to begin with; the camera starts again, in the middle, not turned and at ratio 1, with every stage.
local Camera2D = {}
--- The highest world render priority the 2D camera works on (GetCameraFocusPermitPriorityI).
Camera2D.FOCUS_PERMIT_RENDER_PRIORITY = 69
--- Get2DCameraX / Get2DCameraY: the point it looks at.
function Camera2D.getFocus(): (number, number) return 0, 0 end
function Camera2D.getFocusX(): number return 0 end
function Camera2D.getFocusY(): number return 0 end
function Camera2D.getAngleZ(): number return 0 end
function Camera2D.getRatioX(): number return 1 end
function Camera2D.getRatioY(): number return 1 end
--- Get2DCameraRatio: the smaller of the two ratios.
function Camera2D.getRatio(): number return 1 end
function Camera2D.setFocus(x: number, y: number): () end
function Camera2D.setFocusX(x: number): () end
function Camera2D.setFocusY(y: number): () end
--- Set2DCameraAngleZ: degrees.
function Camera2D.setAngleZ(degrees: number): () end
--- Set2DCameraRatio: both ratios at once (2 shows the frame twice as big).
function Camera2D.setRatio(ratio: number): () end
function Camera2D.setRatioX(ratioX: number): () end
function Camera2D.setRatioY(ratioY: number): () end
--- Reset2DCamera: back in the middle, not turned, at ratio 1.
function Camera2D.reset(): () end
--- The matrix the camera makes now: 16 numbers in the layout of @std/matrix (a point of the frame times it is where it is drawn).
function Camera2D.getMatrix(): { number } return {} end

return { Camera = Camera, Fog = Fog, Camera2D = Camera2D }
