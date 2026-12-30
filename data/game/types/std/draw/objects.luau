--!strict
-- Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). Every class has a creator that takes an
-- optional table of properties to start with:
--
--     local sprite = Objects.Sprite2D.new { drawLayer = "effects", blendMode = BlendMode.AddRgb }
--     sprite:setTexture("script/foo/foo.png")
--     sprite.sourceRect = Types.rectFromLTRB(1, 1, 63, 63)
--     sprite.position = Types.vec2(x, y)
local AssetLoad = require("@std/engine/assetload")
local Types = require("@std/core/types")

export type DanmakufuObject = {
  --- The engine's number for the object.
  handle: number,
  --- Rotation about the X axis, in degrees. Default 0.
  angleX: number,
  --- Rotation about the Y axis, in degrees. Default 0.
  angleY: number,
  --- Rotation about the Z axis, in degrees: for a 2D object, its turn on screen (clockwise). Default 0.
  angleZ: number,
  --- All three axes at once, in degrees. Default 0, 0, 0.
  angle: Types.Vec3,
  --- The colour the picture is multiplied by. Default white (255, 255, 255), which leaves it as it is.
  color: Types.Rgb,
  --- 0 (invisible) to 255 (opaque). Default 255.
  alpha: number,
  --- An Enums.BlendMode. Default Alpha.
  blendMode: number,
  --- Whether it is drawn. Default true.
  visible: boolean,
  --- Composes this object's position, angle and scale under another object's world transform each frame. nil detaches. Default nil.
  relativeObject: DanmakufuObject?,
  --- Loads and assigns a custom shader program by file path.
  setShader: (self: DanmakufuObject, path: string) -> (),
  resetShader: (self: DanmakufuObject) -> (),
  --- Draws the object with a material (@std/draw/material): its shader with the material's values. True if it took it; resetShader takes it off.
  setMaterial: (self: DanmakufuObject, material: { handle: number }) -> boolean,
  delete: (self: DanmakufuObject) -> (),
  --- True once the object was deleted (by delete, or at the end of the stage).
  isDeleted: boolean,
  --- Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only).
  deleted: Types.Waitable,
  --- A task that belongs to the object: f(...) runs like task.spawn's and ends at the wait it is in once the object is deleted, as do the tasks it spawns.
  spawn: <T...>(self: DanmakufuObject, f: (T...) -> (), T...) -> Types.Task,
  --- The running task belongs to the object from here on: it ends at its next wait once the object is deleted. If the object is already gone the task ends here.
  ownTask: (self: DanmakufuObject) -> (),
  --- Obj_GetType: an Enums.ObjectType (read-only).
  objectType: number,
  --- Obj_GetExistFrame: the frames the object has lived (read-only).
  existFrame: number,
  --- Where the object is drawn: a named draw layer (@std/draw/layers), e.g. "effects". Default nil: drawn with the bullets.
  drawLayer: string?,
  --- The object's place among the others on its draw layer: a higher number is in front. Default 0. Equal ones are drawn in the order they were made, unless moved. Bullets, items, enemies and the player are drawn just in front of the 0s of their layer.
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

--- A drawn object that shows a picture: all but Mesh (its textures come from its model file) and Text (it draws its letters).
--- Where an object drawn in 2D is and its size (Sprite2D, SpriteList2D, Primitive2D, Text, ParticleList2D). It is drawn flat, so it
--- has no depth: a z given anyway is left out.
export type Placed2D = {
  --- Where it is drawn, in pixels of its layer (frame pixels in the stage frame). Default 0, 0.
  position: Types.Vec2,
  --- The size factor across and down. Default 1, 1.
  scale: Types.Vec2,
}

--- Where an object in the 3D scene is and its size (Sprite3D, Primitive3D, Mesh, Trajectory3D, ParticleList3D).
export type Placed3D = {
  --- Where it is, in world units. Default 0, 0, 0.
  position: Types.Vec3,
  --- The size factor along each axis. Default 1, 1, 1.
  scale: Types.Vec3,
}

export type TexturedObject = DanmakufuObject & {
  --- ObjPrim_SetTexture: the picture file the object draws (loaded now if it was not loaded before), or a render target ("__" names).
  setTexture: (self: TexturedObject, path: string) -> (),
  --- ObjRender_SetTextureFilterMin: how the picture is sampled when it is shrunk, an Enums.TextureFilter. Default Linear. Write-only.
  filterMin: number,
  --- ObjRender_SetTextureFilterMag: the same when it is enlarged. Default Linear. Write-only.
  filterMag: number,
  --- ObjRender_SetTextureFilterMip: the same between its mip levels. Default None (no mipmaps), until filterMin or filterMag is set: that makes it Linear too unless it was set itself. Write-only.
  filterMip: number,
  --- ObjRender_SetTextureFilter: all three at once (the magnifying and mip filters follow the shrinking one by default).
  setTextureFilter: (self: TexturedObject, minFilter: number, magFilter: number?, mipFilter: number?) -> (),
}

--- The depth settings of the objects drawn in 3D (Sprite3D, Primitive3D, ParticleList3D, Trajectory3D, Mesh); 2D objects are drawn without depth.
export type DepthSettings = {
  --- Whether the object writes its depth, so that 3D objects drawn later hide behind it. Default true for a Mesh, false for the others.
  zWrite: boolean,
  --- Whether the object is hidden behind 3D objects drawn before it that wrote their depth. Default true for Mesh, Sprite3D, Primitive3D and ParticleList3D, false for a Trajectory3D.
  zTest: boolean,
  --- Which sides of the object's triangles are not drawn, an Enums.CullMode. Default None.
  cullingMode: number,
}

--- A textured object drawn as quads, each showing a rectangle of its picture: sprites, sprite lists (the next quad) and particle lists (every particle's quad).
export type QuadObject = TexturedObject & {
  --- The part of the texture shown, in pixels; fractions are kept (an edge between two pixels shows a blend of both).
  sourceRect: Types.Rect,
  --- Where it is drawn relative to the object's position.
  destRect: Types.Rect,
  --- ObjSprite2D_SetDestCenter: draws the picture centred on the object's position, at the size of sourceRect (set that first, if it is not the whole texture). On a Sprite2D and a SpriteList2D it follows the source rectangle from then on; on the others it is worked out once, now.
  setDestCenter: (self: QuadObject) -> (),
  --- ObjSprite3D_SetSourceDestRect: shows the part `rect` of the texture centred on the object's position, at its size (sourceRect, then setDestCenter).
  setSourceDestRect: (self: QuadObject, rect: Types.Rect) -> (),
}

--- What the creators take: any property of the object being made. What is left out keeps its default (see DanmakufuObject and the object's own type).
export type ObjectOptions = {
  --- {x, y} for a 2D object, {x, y, z} for a 3D one.
  position: (Types.Vec2 | Types.Vec3)?,
  angleX: number?,
  angleY: number?,
  angleZ: number?,
  angle: Types.Vec3?,
  --- {x, y} for a 2D object, {x, y, z} for a 3D one.
  scale: (Types.Vec2 | Types.Vec3)?,
  color: Types.Rgb?,
  alpha: number?,
  blendMode: number?,
  --- (only on the objects drawn in 3D)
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
export type Sprite2D = QuadObject & Placed2D & {
  --- The part of the texture shown, in pixels. Default the whole texture.
  sourceRect: Types.Rect,
  --- Where it is drawn relative to the object's position. Default as large as sourceRect, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture.
  destRect: Types.Rect,
}

--- One part of every vertex of a primitive as a list, counted from 1 (positions, uvs, colors, normals): a view of the engine's vertices, as long as vertexCount. arr[i] reads or writes one; set, get and fill many in one engine call; `for i, v in arr` goes through a copy.
export type VertexArray<T> = {
  [number]: T,
  --- Sets the part of the vertices from `first` (1 by default) on to `values`, in one engine call.
  set: (self: VertexArray<T>, values: { T }, first: number?) -> (),
  --- The part of `count` vertices from `first` (default: 1, and every one left), as a new list.
  get: (self: VertexArray<T>, first: number?, count: number?) -> { T },
  --- Sets the part of every vertex to `value`.
  fill: (self: VertexArray<T>, value: T) -> (),
}

--- A vertex as prim[i] reads it; writing prim[i] sets the parts the table has.
export type PrimitiveVertex = { position: Types.Vec3?, uv: Types.Uv?, color: Types.Rgba? }

--- The order a primitive's vertices are drawn in, as vertex numbers from 1. Unset, they are drawn as numbered; #indices is how many are drawn.
export type PrimitiveIndices = {
  --- Draws the vertices in this order (an empty list is reset()); an index that is not a vertex is an error.
  set: (self: PrimitiveIndices, list: { number }) -> (),
  --- Back to drawing the vertices as they are numbered.
  reset: (self: PrimitiveIndices) -> (),
  --- The indices drawn, as a new list.
  get: (self: PrimitiveIndices) -> { number },
}

--- A mesh whose vertices a script edits (2D or 3D). prim[i] is vertex i counted from 1 (the setVertex* methods count from 0).
export type Primitive = TexturedObject & {
  [number]: PrimitiveVertex,
  --- The vertices' positions, relative to the object's position.
  positions: VertexArray<Types.Vec3>,
  --- The vertices' texture coordinates as 0..1 fractions (setVertexUVT takes pixels).
  uvs: VertexArray<Types.Uv>,
  --- The vertices' colours with alpha.
  colors: VertexArray<Types.Rgba>,
  --- The order the vertices are drawn in: indices:set({ 1, 2, 3, 3, 2, 4 }) is a square of two triangles.
  indices: PrimitiveIndices,
  --- An Enums.PrimitiveType. Default TriangleList.
  primitiveType: number,
  --- How many vertices there are; set it before the vertices. Default 0, at most 65536. New vertices are at 0, 0, 0, white and opaque.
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
  --- ObjPrim_SetVertexColorHSV: hue in degrees, saturation and value 0-255 (see @std/core/color).
  setVertexColorHsv: (self: Primitive, index: number, hue: number, saturation: number, value: number) -> (),
}

--- A primitive in the 3D world.
--- A primitive drawn in 2D.
export type Primitive2D = Primitive & Placed2D

export type Primitive3D = Primitive & DepthSettings & Placed3D & {
  --- The vertices' normals, for lighting: {0, 0, 1} at first.
  normals: VertexArray<Types.Vec3>,
}

--- A static 3D model.
export type Mesh = DanmakufuObject & DepthSettings & Placed3D & {
  --- The model is placed like a sprite (pixels of its layer, y running down) instead of in the 3D world (write-only). Default false.
  coordinate2D: boolean,
  --- Loads the model (glTF 2 or .glb, .fbx, .obj); true if it loaded. Its textures come from the model file itself.
  load: (self: Mesh, path: string) -> boolean,
}

--- A batch of sprites sharing one texture and one draw call. Set position, angleZ, scale and colour, then addVertex() to bake the
--- current transform into the next quad; repeat; call clearVertexCount() each frame before baking them again.
export type SpriteList2D = QuadObject & Placed2D & {
  --- The part of the texture the next quad shows, in pixels. Default the whole texture: call setTexture before addVertex.
  sourceRect: Types.Rect,
  --- Where the next quad is drawn relative to the object's position. Default as large as sourceRect, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture.
  destRect: Types.Rect,
  --- Bakes the object's current position, angle, scale, colour and alpha as the next quad of the batch. Setting them afterwards does not change the quads already added.
  addVertex: (self: SpriteList2D) -> (),
  --- Drops every baked quad.
  clearVertexCount: (self: SpriteList2D) -> (),
  --- ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in (write-only). Default false.
  autoClearVertexCount: boolean,
  --- Marks the batch closed and resets position, angle and scale to identity.
  closeVertex: (self: SpriteList2D) -> (),
}

--- A textured quad in the 3D world.
export type Sprite3D = QuadObject & DepthSettings & Placed3D & {
  --- The part of the texture shown, in pixels. Default the whole texture.
  sourceRect: Types.Rect,
  --- The quad's corners in the object's own space. Default as large as sourceRect (0, 0, width, height), one world unit for each pixel; 0, 0, 1, 1 without a texture.
  destRect: Types.Rect,
  --- When on, the quad always faces the camera whatever the object's own angle is. Default false.
  billboard: boolean,
}

--- The path of a moving point, drawn as a ribbon: every frame it records where the object is (position) and draws a ribbon through the recorded points, oldest to newest. A texture can be put on it (setTexture).
export type Trajectory3D = TexturedObject & DepthSettings & Placed3D & {
  --- ObjTrajectory3D_SetInitialPoint: the two points the ribbon starts from, before the object has moved.
  setInitialLine: (self: Trajectory3D, first: Types.Vec3, second: Types.Vec3) -> (),
  --- How many points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived (read-only).
  pointCount: number,
  --- ObjTrajectory3D_SetAlphaVariation: 0 keeps the ribbon equally opaque all along; 1 fades its tail out completely. Default 0.
  alphaVariation: number,
  --- ObjTrajectory3D_SetComplementCount: how many smoothing segments are put between each two recorded points. Default 0: straight lines.
  complementCount: number,
}

--- One quad drawn many times in one call. Describe the quad once (sourceRect and destRect), then every frame addInstance for each
--- particle: the list forgets them at the end of the frame.
export type ParticleList = QuadObject & {
  --- The part of the texture each particle shows, in pixels. Default empty (0, 0, 0, 0). Reads nil until set.
  sourceRect: Types.Rect,
  --- Each particle's quad around its position. Default empty (0, 0, 0, 0): nothing is seen until it is set. Reads nil until set.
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

--- A particle list drawn in 2D.
export type ParticleList2D = ParticleList & Placed2D

--- A particle list in the 3D world.
export type ParticleList3D = ParticleList & DepthSettings & Placed3D

--- Laid-out text (one sprite per glyph, so it has no setTexture).
export type Text = DanmakufuObject & Placed2D & {
  --- The string shown (markup of the engine's text syntax is read unless syntacticAnalysis is off). Default "".
  content: string,
  --- The font family name, custom font alias, or loaded font path (ObjText_SetFontType). Empty = engine default.
  fontFamily: string,
  --- Switches fontFamily; returns false (leaving the font unchanged) if no loaded or installed font matches.
  trySetFontFamily: (self: Text, family: string) -> boolean,
  --- The height of the letters, in pixels. Default 20.
  fontSize: number,
  --- Default false.
  fontBold: boolean,
  --- Default false.
  fontItalic: boolean,
  --- Default false.
  fontUnderline: boolean,
  --- The colour at the top of each letter; it shades into fontColorBottom downwards. Default white (255, 255, 255).
  fontColorTop: Types.Rgb,
  --- The colour at the bottom of each letter. Default white (255, 255, 255).
  fontColorBottom: Types.Rgb,
  --- How thick the outline is, in pixels. Default 0: an outline needs this and fontBorderType.
  fontBorderWidth: number,
  --- The outline around the letters, an Enums.TextBorderType. Default None.
  fontBorderType: number,
  --- The colour of the outline. Default white (255, 255, 255).
  fontBorderColor: Types.Rgb,
  --- The width, in pixels, at which a line wraps. Default 0: no limit.
  maxWidth: number,
  --- The height, in pixels, past which lines are not drawn. Default 0: no limit.
  maxHeight: number,
  --- Extra space between lines, in pixels. Default 4.
  linePitch: number,
  --- Extra space between letters, in pixels. Default 0.
  sidePitch: number,
  --- Fixed horizontal advance per glyph, in pixels (0 = use each glyph's natural advance). Default 0.
  fixedWidth: number,
  --- An Enums.TextAlignment (Left, Right or Center), within maxWidth. Default Left.
  horizontalAlignment: number,
  --- An Enums.TextAlignment (Top, Bottom or Center), within maxHeight. Default Top.
  verticalAlignment: number,
  --- Whether the markup in the text is read; false shows it as written. Default true.
  syntacticAnalysis: boolean,
  --- A colour and alpha every letter is multiplied by, on top of the font colours. Default white and opaque (255, 255, 255, 255).
  vertexColor: { r: number, g: number, b: number, a: number },
  --- ObjText_SetTransCenter: the point the text turns and scales about, {x, y} in the text's own pixels, when autoTransCenter is off. Default 0, 0.
  transCenter: { x: number, y: number },
  --- ObjText_SetAutoTransCenter: turn and scale about the middle of the text instead. Default true.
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
  Primitive2D = {} :: { new: (options: ObjectOptions?) -> Primitive2D },
  Primitive3D = {} :: { new: (options: ObjectOptions?) -> Primitive3D },
  Mesh = {} :: {
    new: (options: ObjectOptions?) -> Mesh,
    --- Loads a model now and keeps it until it is unloaded, so that the mesh that loads it later does not stall a frame; true if it loaded.
    preload: (path: string) -> boolean,
    --- The same on a worker thread, so the game keeps running meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the model loaded.
    preloadAsync: (path: string) -> AssetLoad.AssetLoad,
    --- Lets go of a model kept by preload, preloadAsync or load. The meshes that show it stay as they are.
    unload: (path: string) -> (),
  },
  SpriteList2D = {} :: { new: (options: ObjectOptions?) -> SpriteList2D },
  Sprite3D = {} :: { new: (options: ObjectOptions?) -> Sprite3D },
  Trajectory3D = {} :: { new: (options: ObjectOptions?) -> Trajectory3D },
  ParticleList2D = {} :: { new: (options: ObjectOptions?) -> ParticleList2D },
  ParticleList3D = {} :: { new: (options: ObjectOptions?) -> ParticleList3D },
  Text = {} :: {
    new: (options: ObjectOptions?) -> Text,
    --- Loads a .ttf/.otf/.ttc font file (including from archives) and registers it under its path, its OpenType family names, and optional alias. Returns true if it loaded.
    loadFont: (path: string, alias: string?) -> boolean,
  },
}

return Objects
