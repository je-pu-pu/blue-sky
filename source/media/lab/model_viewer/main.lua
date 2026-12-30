title = "モデルと見た目を選ぶ"

local ORIGINAL = "（元のまま）"

params = {
	model = { "モデル", model_names(), "goal" },
	look  = { "見た目（シェーダー）", { ORIGINAL, table.unpack( shader_names() ) } },
	group = { "替える面のまとまり（0 は全部）", 0, 8, 0 },

	x     = { "位置 x", -10, 10, 0 },
	y     = { "位置 y", -10, 10, 0 },
	z     = { "位置 z", -10, 10, 0 },
	pitch = { "回転 x（度）", -180, 180, 0 },
	yaw   = { "回転 y（度）", -180, 180, 0 },
	roll  = { "回転 z（度）", -180, 180, 0 },

	fov   = { "視野の角度（度）", 1, 170, 60 },
	near  = { "映る距離の近い方", 0.05, 3000, 0.05 },
	far   = { "映る距離の遠い方", 0.1, 3000, 1500 },
}

local models = {}		-- 一度置いたモデル（名前 → 物）
local shown_model, shown_look

local function show_model( name )
	if shown_model then models[ shown_model ]:set_visible( false ) end

	models[ name ] = models[ name ] or add_model( name )
	models[ name ]:set_visible( true )
	shown_model, shown_look = name, ORIGINAL
end

local function change_look( o, look, group )
	-- 骨のあるモデルに使えない見た目もある。止めずに、理由を物の下に出す
	local ok, reason = pcall( function()
		if group > 0 then o:set_shader( look, group ) else o:set_shader( look ) end
	end )

	o:set_label( ok and "" or reason )
end

function setup()
	camera( 10, 0, 8 )
	background( 0.1, 0.1, 0.12 )
end

function update( dt )
	if params.model ~= shown_model then show_model( params.model ) end

	if params.look ~= shown_look then
		if params.look == ORIGINAL then
			models[ shown_model ]:set_visible( false )
			models[ shown_model ] = nil
			shown_model = nil
			show_model( params.model )
		else
			change_look( models[ shown_model ], params.look, math.floor( params.group + 0.5 ) )
			shown_look = params.look
		end
	end

	models[ shown_model ]:set_position( params.x, params.y, params.z )
	models[ shown_model ]:set_rotation( params.pitch, params.yaw, params.roll )
	camera_lens( params.fov, params.near, math.max( params.far, params.near + 0.05 ) )
end
