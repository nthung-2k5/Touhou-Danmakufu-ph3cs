-- 4x4 matrices as the old language had them (Direct3D's): a list of 16 numbers, row by row, used with row vectors (v * M), so the
-- translation is in the last row. Every function returns a new matrix and leaves its arguments alone.
local Matrix = {}

local TO_RAD = math.pi / 180

local function copy(m)
  local result = table.create and table.create(16, 0) or {}
  for i = 1, 16 do result[i] = m[i] end
  return result
end

-- The identity.
function Matrix.identity()
  return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }
end

function Matrix.add(a, b)
  local result = {}
  for i = 1, 16 do result[i] = a[i] + b[i] end
  return result
end

function Matrix.subtract(a, b)
  local result = {}
  for i = 1, 16 do result[i] = a[i] - b[i] end
  return result
end

-- a * b: with row vectors this applies a first, then b.
function Matrix.multiply(a, b)
  local result = {}
  for row = 0, 3 do
    for column = 1, 4 do
      local sum = 0
      for k = 1, 4 do sum = sum + a[row * 4 + k] * b[(k - 1) * 4 + column] end
      result[row * 4 + column] = sum
    end
  end
  return result
end

function Matrix.transpose(m)
  local result = {}
  for row = 0, 3 do
    for column = 0, 3 do result[column * 4 + row + 1] = m[row * 4 + column + 1] end
  end
  return result
end

local function determinant(m)
  local m11, m12, m13, m14 = m[1], m[2], m[3], m[4]
  local m21, m22, m23, m24 = m[5], m[6], m[7], m[8]
  local m31, m32, m33, m34 = m[9], m[10], m[11], m[12]
  local m41, m42, m43, m44 = m[13], m[14], m[15], m[16]
  local s0 = m33 * m44 - m34 * m43
  local s1 = m32 * m44 - m34 * m42
  local s2 = m32 * m43 - m33 * m42
  local s3 = m31 * m44 - m34 * m41
  local s4 = m31 * m43 - m33 * m41
  local s5 = m31 * m42 - m32 * m41
  return m11 * (m22 * s0 - m23 * s1 + m24 * s2)
    - m12 * (m21 * s0 - m23 * s3 + m24 * s4)
    + m13 * (m21 * s1 - m22 * s3 + m24 * s5)
    - m14 * (m21 * s2 - m22 * s4 + m23 * s5)
end

function Matrix.determinant(m) return determinant(m) end

-- The inverse. A matrix with no inverse comes back unchanged, as the original's does.
function Matrix.inverse(m)
  local det = determinant(m)
  if det == 0 then return copy(m) end
  local a = {}
  for i = 1, 16 do a[i] = m[i] end
  -- cofactors of the 4x4: each is the determinant of the 3x3 left when a row and a column go, with its sign
  local function minor(row, column)
    local values = {}
    for r = 0, 3 do
      if r ~= row then
        for c = 0, 3 do
          if c ~= column then values[#values + 1] = a[r * 4 + c + 1] end
        end
      end
    end
    local v1, v2, v3, v4, v5, v6, v7, v8, v9 = table.unpack(values)
    return v1 * (v5 * v9 - v6 * v8) - v2 * (v4 * v9 - v6 * v7) + v3 * (v4 * v8 - v5 * v7)
  end
  local result = {}
  for row = 0, 3 do
    for column = 0, 3 do
      local sign = (row + column) % 2 == 0 and 1 or -1
      -- the inverse is the transposed cofactor matrix over the determinant
      result[column * 4 + row + 1] = sign * minor(row, column) / det
    end
  end
  return result
end

-- a / b: a times the inverse of b.
function Matrix.divide(a, b) return Matrix.multiply(a, Matrix.inverse(b)) end

local function cross(a, b) return a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x end

local function normalize(x, y, z)
  local length = math.sqrt(x * x + y * y + z * z)
  if length == 0 then return x, y, z end
  return x / length, y / length, z / length
end

local function lookAt(eye, target, up, rightHanded)
  local zx, zy, zz
  if rightHanded then
    zx, zy, zz = normalize(eye.x - target.x, eye.y - target.y, eye.z - target.z)
  else
    zx, zy, zz = normalize(target.x - eye.x, target.y - eye.y, target.z - eye.z)
  end
  local xx, xy, xz = normalize(cross(up, { x = zx, y = zy, z = zz }))
  local yx, yy, yz = cross({ x = zx, y = zy, z = zz }, { x = xx, y = xy, z = xz })
  return {
    xx, yx, zx, 0,
    xy, yy, zy, 0,
    xz, yz, zz, 0,
    -(xx * eye.x + xy * eye.y + xz * eye.z), -(yx * eye.x + yy * eye.y + yz * eye.z), -(zx * eye.x + zy * eye.y + zz * eye.z), 1,
  }
end

-- MatrixLookatLH / MatrixLookatRH: the view matrix of a camera at `eye` looking at `target` with `up` as its up, in a left- or
-- right-handed coordinate system. The points are {x, y, z}.
function Matrix.lookAtLH(eye, target, up) return lookAt(eye, target, up, false) end
function Matrix.lookAtRH(eye, target, up) return lookAt(eye, target, up, true) end

-- MatrixTransformVector: the vector {x, y, z} (taken as x, y, z, 1) times the matrix; returns {x, y, z, w}.
function Matrix.transformVector(v, m)
  local x, y, z = v.x, v.y, v.z
  return {
    x = x * m[1] + y * m[5] + z * m[9] + m[13],
    y = x * m[2] + y * m[6] + z * m[10] + m[14],
    z = x * m[3] + y * m[7] + z * m[11] + m[15],
    w = x * m[4] + y * m[8] + z * m[12] + m[16],
  }
end

-- MatrixRotate: the matrix followed by a rotation of angleX, angleY and angleZ degrees (roll about z, then pitch about x, then yaw
-- about y, like D3DXMatrixRotationYawPitchRoll).
function Matrix.rotate(m, angleX, angleY, angleZ)
  local sx, cx = math.sin(angleX * TO_RAD), math.cos(angleX * TO_RAD)
  local sy, cy = math.sin(angleY * TO_RAD), math.cos(angleY * TO_RAD)
  local sz, cz = math.sin(angleZ * TO_RAD), math.cos(angleZ * TO_RAD)
  local roll = { cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }
  local pitch = { 1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1 }
  local yaw = { cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1 }
  return Matrix.multiply(m, Matrix.multiply(Matrix.multiply(roll, pitch), yaw))
end

return Matrix
