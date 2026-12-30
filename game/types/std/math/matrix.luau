--!strict
-- 4x4 matrices as the old language had them (Direct3D's): a list of 16 numbers, row by row, used with row vectors (v * M), so the
-- translation is in the last row. Every function returns a new matrix and leaves its arguments alone.
--
--     local turned = Matrix.rotate(Matrix.identity(), 0, 90, 0)
--     local point = Matrix.transformVector(Types.vec3(1, 0, 0), turned)
local Types = require("@std/core/types")

export type Matrix4 = { number }

local Matrix = {}

--- MatrixIdentity: the matrix that changes nothing.
function Matrix.identity(): Matrix4 return {} end
--- MatrixAdd: a + b, element by element.
function Matrix.add(a: Matrix4, b: Matrix4): Matrix4 return a end
--- MatrixSubtract: a - b, element by element.
function Matrix.subtract(a: Matrix4, b: Matrix4): Matrix4 return a end
--- a * b: with row vectors this applies a first, then b.
function Matrix.multiply(a: Matrix4, b: Matrix4): Matrix4 return a end
--- a / b: a times the inverse of b.
function Matrix.divide(a: Matrix4, b: Matrix4): Matrix4 return a end
--- MatrixTranspose: rows become columns.
function Matrix.transpose(m: Matrix4): Matrix4 return m end
--- MatrixDeterminant
function Matrix.determinant(m: Matrix4): number return 0 end
--- The inverse. A matrix with no inverse comes back unchanged, as the original's does.
function Matrix.inverse(m: Matrix4): Matrix4 return m end
--- MatrixLookatLH / MatrixLookatRH: the view matrix of a camera at `eye` looking at `target` with `up` as its up, in a left- or right-handed coordinate system.
function Matrix.lookAtLH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4 return {} end
--- MatrixLookatRH: lookAtLH in a right-handed coordinate system.
function Matrix.lookAtRH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4 return {} end
--- MatrixTransformVector: the vector (taken as x, y, z, 1) times the matrix.
function Matrix.transformVector(v: Types.Vec3, m: Matrix4): { x: number, y: number, z: number, w: number } return nil :: any end
--- MatrixRotate: the matrix followed by a rotation of angleX, angleY and angleZ degrees (roll about z, then pitch about x, then yaw about y, like D3DXMatrixRotationYawPitchRoll).
function Matrix.rotate(m: Matrix4, angleX: number, angleY: number, angleZ: number): Matrix4 return m end

return Matrix
