title = "立体に点で描く"

local PENS = {
	"white-hard-pen", "white-soft-pen", "bump-hard-pen", "bump-cross-pen", "white-grass-pen",
	"white-hard-round-rect-pen", "white-hard-round-rect-stroke-pen", "arrow-pen",
}

local FIXED, PER_STROKE, PER_POINT, RAINBOW = "そのまま", "1 筆ごとに変わる", "点ごとに変わる", "虹の順に変わる"
local SKIES = { "sky-box-sky", "sky-box-3", "sky-box-star-2", "sky-box-moon" }

params = {
	side  = { "立方体の 1 辺の点の数", 1, 100, 100 },
	dot   = { "立方体の点の大きさ", 0.01, 1, 0.2 },
	pen   = { "筆の画像", PENS },

	draw  = { "左ドラッグで描く（回すのは右ドラッグ）", false },
	erase = { "描かずに消す（ペンの尻側でも消える）", false },
	depth = { "描く面の奥行き", -1, 1, 0 },
	width = { "筆の太さ", 0.05, 2, 1 },
	r     = { "筆の色 赤", 0, 1, 0 },
	g     = { "筆の色 緑", 0, 1, 0 },
	b     = { "筆の色 青", 0, 1, 0 },
	color = { "色の変え方", { FIXED, PER_STROKE, PER_POINT, RAINBOW } },
	sway  = { "描くほど色がずれる幅", 0, 0.1, 0.02 },
	plane = { "描く面に板を出す", false },
	alpha = { "板の濃さ", 0, 1, 0.3 },
	sky   = { "空", SKIES },
	clear = { "全部消す" },
}

local points, cursor, plane			-- 描いた点・筆の先の印・描く面の板
local sky_name
local hue = 0
local side, dot, pen_image
local last = {}						-- 前に描いた点
local is_drawing = false
local cr, cg, cb = 0, 0, 0

function setup()
	camera( 2.4, 30, 20 )
	camera_lens( 90 )

	points, cursor = add_points(), add_points()
	points:set_shader( "drawing_point" )
	cursor:set_shader( "drawing_point" )

	plane = add_model( "plane" )
	plane:set_shader( "unicolor" )
end

-- 色相（0 から 1）を、鮮やかな色にする
local function rainbow( h )
	local function level( shift ) return math.min( math.max( math.abs( ( h + shift ) % 1 * 6 - 3 ) - 1, 0 ), 1 ) end
	return level( 0 ), level( 2 / 3 ), level( 1 / 3 )
end

local function sway( c )
	return math.min( math.max( c + ( math.random() * 2 - 1 ) * params.sway, 0 ), 1 )
end

local function choose_color()
	if params.color == FIXED then
		if not is_drawing then cr, cg, cb = params.r, params.g, params.b end
		cr, cg, cb = sway( cr ), sway( cg ), sway( cb )
	elseif params.color == RAINBOW then
		hue = ( hue + 0.005 ) % 1
		cr, cg, cb = rainbow( hue )
	elseif params.color == PER_POINT or not is_drawing then
		cr, cg, cb = math.random(), math.random(), math.random()
	end
end

local function draw()
	local x, y, z, pressure, is_eraser, azimuth, altitude = pen( params.depth )

	show_text( string.format( "場所 %.2f, %.2f, %.2f\n押す強さ %.2f\n傾き %.0f, %.0f\n点 %d 個", x, y, z, pressure, azimuth, altitude, points:point_count() ) )

	local size = pressure * pressure * params.width

	cursor:clear_points()
	cursor:add_point( x, y, z, 0.1 * params.width, params.r, params.g, params.b )

	if pressure <= 0 then
		is_drawing = false
	elseif is_eraser or params.erase then
		points:erase_points( x, y, z, pressure * 0.1 * params.width )
	elseif not is_drawing or x ~= last.x or y ~= last.y or z ~= last.z then
		choose_color()
		points:add_point( x, y, z, size, cr, cg, cb )
		last = { x = x, y = y, z = z }
		is_drawing = true
	end
end

function update( dt )
	if params.pen ~= pen_image then
		pen_image = params.pen
		points:set_texture( "pen_texture", "media/texture/pen/" .. pen_image .. ".png" )
		cursor:set_texture( "pen_texture", "media/texture/pen/" .. pen_image .. ".png" )
	end

	-- 立方体の作り方を変えたら、描いた点も消して作り直す
	if math.floor( params.side ) ~= side or params.dot ~= dot then
		side, dot = math.floor( params.side ), params.dot
		points:clear_points()
		points:add_point_cube( side, dot )
	end

	if params.sky ~= sky_name then
		sky_name = params.sky
		sky( sky_name )
	end

	plane:set_visible( params.plane )
	plane:set( "color", params.r, params.g, params.b, params.alpha )
	place_on_pen_plane( plane, params.depth )

	if params.clear then points:clear_points() end

	use_left_drag( params.draw )
	cursor:set_visible( params.draw )
	if params.draw then draw() else show_text( "" ) end
end
