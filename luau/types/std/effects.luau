--!strict
-- The effects stage scripts commonly use (a port of script/default_system/Default_Effect.txt).
--
--     task.spawn(Effects.explosionA, boss.x, boss.y, 8, 0.1)
--     boss:delete()
local Effects = {}

--- A white flash that grows and fades at (x, y). `dAlpha` is how much brightness is lost per frame (of 255), `dScale` how much it
--- grows per frame. Run it as a task:  task.spawn(Effects.explosionA, x, y, 10, 0.6)
function Effects.explosionA(x: number, y: number, dAlpha: number, dScale: number): () end

return Effects
