title = "粒が噴き出す（10 万個）"

params = {
	image = { "粒の画像", { "circle", "white-soft-pen", "white-hard-pen", "bump-hard-pen", "bump-cross-pen", "white-grass-pen", "arrow-pen" } },
}

local image

function setup()
	camera( 130, 0, 5 )		-- 粒は 120m ほどまで上がる
	camera_lens( 60 )
	background( 0, 0, 0 )

	p = add_particles()			-- 10 万個の動きは C++（core::ecs::ParticleSystem）が計算する
	p:set_position( 0, -60, 0 )
	p:set_shader( "point_sprite" )
end

function update( dt )
	if params.image ~= image then
		image = params.image
		p:set_texture( "model_texture", "media/texture/pen/" .. image .. ".png" )
	end
end
