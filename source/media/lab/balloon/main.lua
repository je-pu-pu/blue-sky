title = "風船をなめらかに・押し出し"

params = {
	split  = { "分割数", 1, 32, 12 },
	smooth = { "なめらかさ", 0, 1, 0.5 },
	push   = { "押し出す量", 0, 4, 1 },
	detail = { "細かい向きの絵", 0, 2, 1 },
	gloss  = { "つや", 0, 1, 0.5 },
	lines  = { "三角形の線を重ねる", false },
	speed  = { "回る速さ（度／秒）", 0, 90, 0 },
}

-- 並べる 3 つ。smooth・push は、その風船に効かせるか
local balloons = {
	{ label = "元の形",             x = -0.62, smooth = 0, push = 0 },
	{ label = "なめらか",           x =  0,    smooth = 1, push = 0 },
	{ label = "なめらか＋押し出し", x =  0.62, smooth = 1, push = 1 },
}

local function add_balloon( x, shader )
	local o = add_model( "balloon", x, 0, 0 )
	o:set_shader( shader )
	o:set_texture( "displacement_texture", "media/model/balloon-disp2.png" )
	return o
end

function setup()
	camera( 3.2, 0, 5 )		-- 離れる距離 (m)・横から見る角度・見下ろす角度
	background( 0.62, 0.78, 0.90 )
	light( 0.5, -0.7, 0.8 )

	for _, b in ipairs( balloons ) do
		b.body = add_balloon( b.x, "balloon" )
		b.body:set_texture( "normal_texture", "media/model/balloon-norm.png" )
		b.body:set_label( b.label )

		b.line = add_balloon( b.x, "balloon_line" )
	end
end

function update( dt )
	for _, b in ipairs( balloons ) do
		for _, o in ipairs( { b.body, b.line } ) do
			-- 分けない風船は 1（元の三角形のまま）
			o:set( "split", b.smooth == 1 and params.split or 1 )
			o:set( "smoothness", params.smooth * b.smooth )
			o:set( "push", params.push * b.push )
			o:rotate( 0, params.speed * dt, 0 )
		end

		b.body:set( "detail", params.detail * b.push )
		b.body:set( "gloss", params.gloss )
		b.line:set_visible( params.lines )
	end
end
