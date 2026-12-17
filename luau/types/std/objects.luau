--!strict
-- Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). Every class has a creator that takes an
-- optional table of properties to start with:
--
--     local sprite = Objects.Sprite2D.new { drawLayer = "effects", blendMode = BlendMode.AddRgb }
--     sprite:setTexture("script/foo/foo.png")
--     sprite.sourceRect = Types.rectFromLTRB(1, 1, 63, 63)
--     sprite.position = Types.vec3(x, y, 0)
local Types = require("@std/types")

export type DanmakufuObject = {
  handle: number,
  position: Types.Vec3,
  angleX: number,
  angleY: number,
  angleZ: number,
  --- All three axes at once, in degrees.
  angle: Types.Vec3,
  scale: Types.Vec3,
  color: Types.Rgb,
  --- 0-255
  alpha: number,
  --- An Enums.BlendMode.
  blendMode: number,
  --- Whether the object writes to / is tested against the depth buffer (3D scenes only); both start off.
  zWrite: boolean,
  zTest: boolean,
  --- An Enums.CullMode.
  cullingMode: number,
  visible: boolean,
  --- Composes this object's position, angle and scale under another object's world transform each frame. nil detaches.
  relativeObject: DanmakufuObject?,
  --- Loads and assigns a custom shader program by file path.
  setShader: (self: DanmakufuObject, path: string) -> (),
  resetShader: (self: DanmakufuObject) -> (),
  --- Draws the object with a material (@std/material): its shader with the material's values. True if it took it; resetShader takes it off.
  setMaterial: (self: DanmakufuObject, material: { handle: number }) -> boolean,
  --- Sprites, primitives and particle lists take a texture; on a mesh or text this does nothing.
  setTexture: (self: DanmakufuObject, path: string) -> (),
  delete: (self: DanmakufuObject) -> (),
  --- Obj_GetType: an Enums.ObjectType (read-only).
  objectType: number,
  --- Obj_GetExistFrame: the frames the object has lived (read-only).
  existFrame: number,
  --- ObjRender_SetTextureFilterMin / Mag / Mip: how the picture is sampled when it is shrunk, enlarged and between its mip levels, an Enums.TextureFilter (Linear by default; write-only; sprites, primitives, particle lists and trajectories).
  filterMin: number,
  filterMag: number,
  filterMip: number,
  --- ObjRender_SetTextureFilter: all three at once (the magnifying and mip filters follow the shrinking one by default).
  setTextureFilter: (self: DanmakufuObject, minFilter: number, magFilter: number?, mipFilter: number?) -> (),
  --- Where the object is drawn: a named draw layer (@std/layers), e.g. "effects". nil (drawn with the bullets) until set.
  drawLayer: string?,
  --- The object's place among the others on its draw layer: a higher number is in front (0 at first). Equal ones are drawn in the order they were made, unless moved. Bullets, items, enemies and the player are drawn just in front of the 0s of their layer.
  drawOrder: number,
  --- In front of every other object on its layer (it takes the highest drawOrder there). Done once: what is made or moved later can go in front of it again.
  bringToFront: (self: DanmakufuObject) -> (),
  --- Behind every other object on its layer (it takes the lowest drawOrder there). Done once.
  sendToBack: (self: DanmakufuObject) -> (),
  --- Just in front of `target`, another render object, joining its layer and its drawOrder. Done once: it does not follow the target afterwards.
  bringInFrontOf: (self: DanmakufuObject, target: DanmakufuObject) -> (),
  --- Just behind `target`, another render object, joining its layer and its drawOrder. Done once.
  sendBehind: (self: DanmakufuObject, target: DanmakufuObject) -> (),
}

--- What the creators take: any property of the object being made.
export type ObjectOptions = {
  position: Types.Vec3?,
  angleX: number?,
  angleY: number?,
  angleZ: number?,
  angle: Types.Vec3?,
  scale: Types.Vec3?,
  color: Types.Rgb?,
  alpha: number?,
  blendMode: number?,
  zWrite: boolean?,
  zTest: boolean?,
  cullingMode: number?,
  drawLayer: string?,
  drawOrder: number?,
  visible: boolean?,
  relativeObject: DanmakufuObject?,
  sourceRect: Types.Rect?,
  destRect: Types.Rect?,
  [string]: any,
}

--- A textured quad.
export type Sprite2D = DanmakufuObject & {
  --- The part of the texture shown, in pixels.
  sourceRect: Types.Rect,
  --- Where it is drawn relative to the object's position.
  destRect: Types.Rect,
  --- Centres the destination rectangle on the object's position, sized to the source rectangle.
  setDestCenter: (self: Sprite2D) -> (),
}

--- A mesh whose vertices a script edits (2D or 3D).
export type Primitive = DanmakufuObject & {
  --- An Enums.PrimitiveType.
  primitiveType: number,
  vertexCount: number,
  setVertexPosition: (self: Primitive, index: number, x: number, y: number, z: number) -> (),
  --- Texture coordinates as 0..1 fractions of the texture.
  setVertexUV: (self: Primitive, index: number, u: number, v: number) -> (),
  --- Texture coordinates in pixels of the current texture (set the texture first).
  setVertexUVT: (self: Primitive, index: number, u: number, v: number) -> (),
  setVertexColor: (self: Primitive, index: number, r: number, g: number, b: number) -> (),
  setVertexAlpha: (self: Primitive, index: number, alpha: number) -> (),
  --- ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: the vertex, or nil if there is no such vertex (indices start at 0, like the setters').
  getVertex: (self: Primitive, index: number) -> { position: Types.Vec3, color: Types.Rgb, alpha: number }?,
  getVertexPosition: (self: Primitive, index: number) -> Types.Vec3?,
  getVertexColor: (self: Primitive, index: number) -> Types.Rgb?,
  getVertexAlpha: (self: Primitive, index: number) -> number?,
  --- ObjPrim_SetVertexColorHSV: hue in degrees, saturation and value 0-255 (see @std/color).
  setVertexColorHsv: (self: Primitive, index: number, hue: number, saturation: number, value: number) -> (),
}

--- A static 3D model.
export type Mesh = DanmakufuObject & {
  --- The model is placed like a sprite (pixels of its layer, y running down) instead of in the 3D world (write-only).
  coordinate2D: boolean,
  --- Loads the model (glTF 2 or .glb, .fbx, .obj); true if it loaded. Its textures come from the model file itself.
  load: (self: Mesh, path: string) -> boolean,
}

--- A batch of sprites sharing one texture and one draw call. Set position, angleZ, scale and colour, then addVertex() to bake the
--- current transform into the next quad; repeat; call clearVertexCount() each frame before baking them again.
export type SpriteList2D = DanmakufuObject & {
  sourceRect: Types.Rect,
  destRect: Types.Rect,
  setDestCenter: (self: SpriteList2D) -> (),
  --- Bakes the object's current position, angle and scale as the next quad of the batch.
  addVertex: (self: SpriteList2D) -> (),
  --- Drops every baked quad.
  clearVertexCount: (self: SpriteList2D) -> (),
  --- ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in (write-only).
  autoClearVertexCount: boolean,
  --- Marks the batch closed and resets position, angle and scale to identity.
  closeVertex: (self: SpriteList2D) -> (),
}

--- A textured quad in the 3D world.
export type Sprite3D = DanmakufuObject & {
  --- The part of the texture shown, in pixels.
  sourceRect: Types.Rect,
  --- The quad's corners in the object's own space.
  destRect: Types.Rect,
  --- When on, the quad always faces the camera whatever the object's own angle is.
  billboard: boolean,
  --- Shows the part `rect` of the texture on a quad of that size centred on the object's origin (the old ObjSprite3D_SetSourceDestRect).
  setSourceDestRect: (self: Sprite3D, rect: Types.Rect) -> (),
}

--- The path of a moving point, drawn as a ribbon: every frame it records where the object is (position) and draws a ribbon through the recorded points, oldest to newest. A texture can be put on it (setTexture).
export type Trajectory3D = DanmakufuObject & {
  --- ObjTrajectory3D_SetInitialPoint: the two points the ribbon starts from, before the object has moved.
  setInitialLine: (self: Trajectory3D, first: Types.Vec3, second: Types.Vec3) -> (),
  --- How many points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived (read-only).
  pointCount: number,
  --- ObjTrajectory3D_SetAlphaVariation: 0 keeps the ribbon equally opaque all along; 1 fades its tail out completely.
  alphaVariation: number,
  --- ObjTrajectory3D_SetComplementCount: how many smoothing segments are put between each two recorded points (0 = straight lines).
  complementCount: number,
}

--- One quad drawn many times in one call. Describe the quad once (sourceRect and destRect), then every frame addInstance for each
--- particle: the list forgets them at the end of the frame.
export type ParticleList = DanmakufuObject & {
  sourceRect: Types.Rect,
  destRect: Types.Rect,
  --- Drops every instance added so far this frame.
  clearInstance: (self: ParticleList) -> (),
  --- Adds one particle: a position, a scale (default 1) and an angle in degrees (default 0), optionally a colour (default white) with an
  --- alpha (default 255) and three free numbers `extra` that a custom shader (setShader) can read.
  addInstance: (
    self: ParticleList,
    position: Types.Vec3,
    scale: Types.Vec3?,
    angle: Types.Vec3?,
    color: Types.Rgb?,
    alpha: number?,
    extra: Types.Vec3?
  ) -> (),
}

--- Laid-out text (one sprite per glyph, so setTexture does nothing on it).
export type Text = DanmakufuObject & {
  --- The string shown (markup of the engine's text syntax is read unless syntacticAnalysis is off).
  content: string,
  fontSize: number,
  fontBold: boolean,
  fontItalic: boolean,
  fontUnderline: boolean,
  fontColorTop: Types.Rgb,
  fontColorBottom: Types.Rgb,
  fontBorderWidth: number,
  --- An Enums.TextBorderType.
  fontBorderType: number,
  fontBorderColor: Types.Rgb,
  maxWidth: number,
  maxHeight: number,
  linePitch: number,
  sidePitch: number,
  fixedWidth: number,
  --- An Enums.TextAlignment (Left, Right or Center).
  horizontalAlignment: number,
  --- An Enums.TextAlignment (Top, Bottom or Center).
  verticalAlignment: number,
  syntacticAnalysis: boolean,
  vertexColor: { r: number, g: number, b: number, a: number },
  --- ObjText_SetTransCenter / SetAutoTransCenter: the point the text turns and scales about, {x, y} in the text's own pixels, or (auto, the default) the middle of the text.
  transCenter: { x: number, y: number },
  autoTransCenter: boolean,
  --- ObjText_SetFontWeight: 0-1000. The engine's fonts have a regular and a bold face: 700 and above is bold (write-only).
  fontWeight: number,
  --- ObjText_GetTextLength: how many characters the text has, a full-width one counting for two (half-width kana and ASCII count for one).
  getLength: (self: Text) -> number,
  --- ObjText_GetTextLengthCU: how many glyphs the laid-out text has in all.
  getLengthCU: (self: Text) -> number,
  --- ObjText_GetTextLengthCUL: how many glyphs each line of the laid-out text has.
  getLengthCUL: (self: Text) -> { number },
  --- Measured by the engine after layout (read-only).
  totalWidth: number,
  totalHeight: number,
}

local Objects = {
  Sprite2D = {} :: { new: (options: ObjectOptions?) -> Sprite2D },
  Primitive2D = {} :: { new: (options: ObjectOptions?) -> Primitive },
  Primitive3D = {} :: { new: (options: ObjectOptions?) -> Primitive },
  Mesh = {} :: { new: (options: ObjectOptions?) -> Mesh },
  SpriteList2D = {} :: { new: (options: ObjectOptions?) -> SpriteList2D },
  Sprite3D = {} :: { new: (options: ObjectOptions?) -> Sprite3D },
  Trajectory3D = {} :: { new: (options: ObjectOptions?) -> Trajectory3D },
  ParticleList2D = {} :: { new: (options: ObjectOptions?) -> ParticleList },
  ParticleList3D = {} :: { new: (options: ObjectOptions?) -> ParticleList },
  Text = {} :: { new: (options: ObjectOptions?) -> Text },
}

return Objects
