--!strict
-- How a bullet looks: a graphic of the loaded shot sheet (a DS id) and the frames of its spawn effect. A bare graphic id works
-- anywhere a style is asked for.
--   local Small = Style.new{ graphic = DS.BALL_S_BLUE, delay = 60 }

export type Style = {
  graphic: number,
  delay: number,
  --- This style with another delay.
  withDelay: (self: Style, delay: number) -> Style,
}

local Style = {}
--- A style: the graphic (a DS id) and the frames of its spawn effect (`delay`, 0 by default).
function Style.new(options: { graphic: number, delay: number? }): Style return nil :: any end
--- The graphic and delay of a style or a bare id.
function Style.resolve(style: Style | number): (number, number) return 0, 0 end
return Style
