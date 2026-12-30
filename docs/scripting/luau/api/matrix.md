# @std/math/matrix

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/math/matrix")`

4x4 matrices as the old language had them (Direct3D's): a list of 16 numbers, row by row, used with row vectors (v * M), so the
translation is in the last row. Every function returns a new matrix and leaves its arguments alone.

```lua
local turned = Matrix.rotate(Matrix.identity(), 0, 90, 0)
local point = Matrix.transformVector(Types.vec3(1, 0, 0), turned)
```

## Functions

- `Matrix.identity(): Matrix4` - MatrixIdentity: the matrix that changes nothing.
- `Matrix.add(a: Matrix4, b: Matrix4): Matrix4` - MatrixAdd: a + b, element by element.
- `Matrix.subtract(a: Matrix4, b: Matrix4): Matrix4` - MatrixSubtract: a - b, element by element.
- `Matrix.multiply(a: Matrix4, b: Matrix4): Matrix4` - a * b: with row vectors this applies a first, then b.
- `Matrix.divide(a: Matrix4, b: Matrix4): Matrix4` - a / b: a times the inverse of b.
- `Matrix.transpose(m: Matrix4): Matrix4` - MatrixTranspose: rows become columns.
- `Matrix.determinant(m: Matrix4): number` - MatrixDeterminant
- `Matrix.inverse(m: Matrix4): Matrix4` - The inverse. A matrix with no inverse comes back unchanged, as the original's does.
- `Matrix.lookAtLH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4` - MatrixLookatLH / MatrixLookatRH: the view matrix of a camera at `eye` looking at `target` with `up` as its up, in a left- or right-handed coordinate system.
- `Matrix.lookAtRH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4` - MatrixLookatRH: lookAtLH in a right-handed coordinate system.
- `Matrix.transformVector(v: Types.Vec3, m: Matrix4): { x: number, y: number, z: number, w: number }` - MatrixTransformVector: the vector (taken as x, y, z, 1) times the matrix.
- `Matrix.rotate(m: Matrix4, angleX: number, angleY: number, angleZ: number): Matrix4` - MatrixRotate: the matrix followed by a rotation of angleX, angleY and angleZ degrees (roll about z, then pitch about x, then yaw about y, like D3DXMatrixRotationYawPitchRoll).

## Type `Matrix4`
