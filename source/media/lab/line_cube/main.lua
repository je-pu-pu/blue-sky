title = "線を筆の列で描く（立方体）"

local PENS = {
	"white-hard-pen", "white-soft-pen", "bump-hard-pen", "bump-cross-pen", "white-grass-pen",
	"white-hard-round-rect-pen", "white-hard-round-rect-stroke-pen", "arrow-pen",
}

params = {
	pen   = { "筆の画像", PENS },
	bpm   = { "拍の速さ（1 分あたり）", 30, 240, 120 },
	speed = { "回る速さ（度／秒）", 0, 180, 34 },
	beat  = { "拍で膨らむ大きさ", 0, 0.5, 0.05 },
}

local RED, GREEN, BLUE = { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }

-- 頂点 8 つの位置と色
local corners = {
	{ -1,  1, -1, RED },   { 1,  1, -1, GREEN }, { -1, -1, -1, BLUE },  { 1, -1, -1, RED },
	{ -1,  1,  1, GREEN }, { 1,  1,  1, BLUE },  { -1, -1,  1, RED },   { 1, -1,  1, GREEN },
}

-- 線 12 本。結ぶ頂点の番号
local edges = {
	{ 1, 2 }, { 1, 3 }, { 2, 4 }, { 3, 4 },
	{ 5, 6 }, { 5, 7 }, { 6, 8 }, { 7, 8 },
	{ 1, 5 }, { 2, 6 }, { 3, 7 }, { 4, 8 },
}

local cube, pen
local time, angle, last_step = 0, 0, nil

local function make_lines( scale )
	local points = {}

	for _, edge in ipairs( edges ) do
		for _, n in ipairs( edge ) do
			local c = corners[ n ]
			table.insert( points, { c[ 1 ] * scale, c[ 2 ] * scale, c[ 3 ] * scale, table.unpack( c[ 4 ] ) } )
		end
	end

	return points
end

function setup()
	camera( 10 )
	camera_lens( 90 )
	background( 0, 0, 0 )

	cube = add_lines()
	cube:set_shader( "line_cube" )
end

function update( dt )
	if params.pen ~= pen then
		pen = params.pen
		cube:set_texture( "pen_texture", "media/texture/pen/" .. pen .. ".png" )
	end

	time = time + dt
	angle = angle + params.speed * dt

	-- 1 拍を 8 つに分け、変わり目でだけ形を変える（コマ撮りのように動く）
	local step = math.floor( time * params.bpm / 60 * 8 + 0.5 )

	if step ~= last_step then
		last_step = step
		cube:set_rotation( 0, angle, 0 )
		cube:set_lines( make_lines( step // 2 % 4 == 0 and 1 + params.beat or 1 ) )
	end
end
