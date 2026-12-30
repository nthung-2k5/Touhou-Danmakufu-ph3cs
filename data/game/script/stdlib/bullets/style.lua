-- How a bullet looks: a graphic of the loaded shot sheet (a DS id such as DS.RICE_S_BLUE) and the frames of its spawn effect.
-- Anywhere a style is asked for, a bare graphic id works too (with no delay).
--
--   local Small = Style.new{ graphic = DS.BALL_S_BLUE, delay = 60 }
local Style = {}
Style.__index = Style

function Style.new(options)
  assert(type(options.graphic) == "number", "a style needs a graphic (a shot data id)")
  return setmetatable({ graphic = options.graphic, delay = options.delay or 0 }, Style)
end

-- This style with another delay.
function Style:withDelay(delay) return setmetatable({ graphic = self.graphic, delay = delay }, Style) end

-- The graphic and delay of a style or a bare id.
function Style.resolve(style)
  if type(style) == "number" then return style, 0 end
  if getmetatable(style) == Style then return style.graphic, style.delay end
  error("not a bullet style (Style.new{...} or a shot data id): " .. typeof(style), 3)
end

return Style
