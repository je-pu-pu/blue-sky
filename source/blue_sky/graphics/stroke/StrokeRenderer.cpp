#include "StrokeRenderer.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/StyleObjects.h>

#include <core/graphics/Texture.h>
#include <core/graphics/VertexBuffer.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <thread>

namespace blue_sky::graphics::stroke
{

namespace
{

/// 引き伸ばした物 1 つの、塗りの筆の数の上限（越えるなら、いちばん細い筆を太くする。近くで見る所は、描くときに筆を分ける）
constexpr std::size_t MAX_SCALED_STROKE_COUNT = 300000;

} // namespace

StrokeRenderer::StrokeRenderer( GraphicsManager* graphics_manager )
	: graphics_manager_( graphics_manager )
	, constant_buffer_( std::make_unique< ConstantBufferTyped< StrokeConstantBufferData, core::graphics::shader_slot::constant_buffer::BRUSH > >( graphics_manager->create_constant_buffer( sizeof( StrokeConstantBufferData ), core::graphics::shader_slot::constant_buffer::BRUSH ) ) )
	, builder_( std::max( 1u, std::thread::hardware_concurrency() / 2 ) )	// ゲームと音のために、半分は空けておく
{

}

StrokeRenderer::~StrokeRenderer()
{

}

const StrokeRenderer::StrokeMesh& StrokeRenderer::get_stroke_mesh( const Mesh* mesh, const Vector& size )
{
	const StrokeMeshKey key = { mesh, { size.x(), size.y(), size.z() } };
	StrokeMesh& entry = stroke_meshes_[ key ];

	if ( entry.source != mesh->get_surface() )
	{
		entry.source = mesh->get_surface();
		entry.vertex_buffer.reset();
		entry.cells.clear();

		// 作るのに時間がかかる（大きなメッシュでは 1 秒を超える）ので、別のスレッドで作る（その間も画面を止めない）
		builder_.enqueue< StrokeData >( [surface = mesh->get_surface(), axes = key.second]
		{
			const bool is_scaled = axes != std::array< float_t, 3 > { 1.f, 1.f, 1.f };
			StrokeOptions options;

			if ( is_scaled )
			{
				options.max_stroke_count = MAX_SCALED_STROKE_COUNT;
			}

			StrokeData data;
			data.strokes = build_strokes( is_scaled ? scale_surface( * surface, axes ) : * surface, options );
			data.cells = sort_into_cells( data.strokes );
			return data;
		}, [this, key, source = entry.source] ( StrokeData data ) { store( key, source, std::move( data ) ); } );
	}

	return entry;
}

void StrokeRenderer::store( const StrokeMeshKey& key, const std::shared_ptr< const void >& source, StrokeData data )
{
	StrokeMesh& entry = stroke_meshes_[ key ];

	if ( entry.source != source )
	{
		return;		// 作っている間に、メッシュが読み直された
	}

	entry.cells = std::move( data.cells );

	if ( ! data.strokes.empty() )
	{
		entry.vertex_buffer = graphics_manager_->create_static_vertex_buffer( sizeof( Stroke ), data.strokes.size(), data.strokes.data() );
	}

	debug_log( "[Stroke] 筆のデータを作りました : 筆 " + std::to_string( data.strokes.size() )
		+ "（" + std::to_string( data.strokes.size() * sizeof( Stroke ) / 1024 ) + " KB・区画 " + std::to_string( entry.cells.size() ) + "・残り " + std::to_string( builder_.get_pending_count() ) + "）" );
}

bool StrokeRenderer::is_cell_visible( const StrokeCell& cell, const CellView& view, bool& needs_split ) const
{
	const auto at = [&] ( float_t o, float_t x, float_t y, float_t z ) { return o + cell.center[ 0 ] * x + cell.center[ 1 ] * y + cell.center[ 2 ] * z; };
	const float_t radius = cell.radius * view.scale;
	const float_t z = at( view.origin.z(), view.axis_x.z(), view.axis_y.z(), view.axis_z.z() );
	const float_t far_z = z + radius;
	const float_t near_z = std::max( z - radius, 0.15f );

	needs_split = false;

	if ( far_z < 0.15f )
	{
		return false;
	}

	// 視野の左右・上下の面からの距離（画面の端からはみ出す筆・遅れでずれる筆のために、少し広げる）
	const float_t x = at( view.origin.x(), view.axis_x.x(), view.axis_y.x(), view.axis_z.x() );
	const float_t y = at( view.origin.y(), view.axis_x.y(), view.axis_y.y(), view.axis_z.y() );

	if ( std::abs( x ) * view.px - z * view.margin > radius * view.reach_x
		|| std::abs( y ) * view.py - z * view.margin > radius * view.reach_y )
	{
		return false;
	}

	if ( cell.is_run && data_.fill_overshoot <= 0.f )
	{
		return false;
	}

	if ( cell.width <= 0.f )
	{
		return true;
	}

	// stroke.hlsl の vs_stroke と同じ式で、区画のいちばん近い所・遠い所の太さの段を求める（種によるばらつき ±0.25 を足す）
	const float_t k = cell.width * view.width_scale;
	const float_t thickest = std::log2( k / near_z ) + 0.25f;
	const float_t thinnest = std::log2( k / far_z ) - 0.25f;

	if ( ( ! cell.is_coarsest && thickest < -0.5f ) || ( ! cell.is_finest && thinnest > 2.4f ) )
	{
		return false;
	}

	needs_split = cell.is_finest && thickest > 0.9f;
	return true;
}

void StrokeRenderer::update()
{
	builder_.dispatch_completed();

	const auto& frame = graphics_manager_->get_frame_render_data()->data();

	// 視点は、ビュー行列の逆（右・上・前・位置が並ぶ）から取る
	const Matrix inverse_view = frame.view.inverse();
	const Vector eye = Vector( 0.f, 0.f, 0.f, 1.f ) * inverse_view;
	const Vector front = Vector( 0.f, 0.f, 1.f, 0.f ) * inverse_view;
	const Vector up = Vector( 0.f, 1.f, 0.f, 0.f ) * inverse_view;

	const float_t elapsed_time = frame.time - last_time_;
	last_time_ = frame.time;

	hand_camera_.update( eye, front, up, elapsed_time );

	// 拍の数を数える（拍の頭で BeatProgress が 1 に戻る。拍を見つけるのはシーン : 本編は BGM の音から blue_sky::BeatTracker で）
	const bool is_beat = frame.beat_progress > last_beat_progress_ + 0.5f;

	if ( is_beat )
	{
		data_.beat_count += 1.f;

		if ( frame.time - last_beat_time_ < 2.f )
		{
			beat_interval_ = std::clamp( frame.time - last_beat_time_, 0.2f, 2.f );
		}

		last_beat_time_ = frame.time;
	}

	// 水彩 : 絵の具は前のフレームから引き継いで流し続ける（StyleLab::render_watercolor_strokes）。濡れた絵の具は、場所ごとに時刻をずらして
	// bleed_period 秒ごとに置き足す（シェーダーが決める。いつも画面のどこかで、にじみが始まっている）。拍が来たら、いくつかの場所で一斉に置き足す
	{
		const bool has_beat = frame.time - last_beat_time_ < 2.f;
		const float_t duration = has_beat ? std::min( data_.bleed_duration, beat_interval_ ) : data_.bleed_duration;

		data_.repaint = 0.f;

		if ( frame.time < paint_time_ || ! has_last_view_ )
		{
			data_.repaint = 2.f;
			paint_time_ = frame.time;
		}
		else if ( has_beat && is_beat )
		{
			data_.repaint = 1.f;
			paint_time_ = frame.time;
		}

		data_.delta_time = std::clamp( elapsed_time, 0.f, 0.1f );
		data_.dryness = std::clamp( ( frame.time - paint_time_ ) / std::max( duration, 0.05f ), 0.f, 1.f );	// 前の拍からの乾き具合（表示用）
	}

	// 前のフレームの視点（水彩 : 前のフレームの絵の具を、今の画面のどこへ持ってくるか）。行は横ベクトルに掛ける : 今のビュー → 世界 → 前のビュー
	data_.reproject = has_last_view_ ? inverse_view * last_view_ : Matrix::identity();
	last_view_ = frame.view;
	has_last_view_ = true;

	last_beat_progress_ = frame.beat_progress;

	// コマ : 手で描くアニメーションのように、コマごとに描き直す。荒さはコマが始まったときに決め、コマの間は変えない
	// （同じ形を少しずつ縮めると、計算で動かしているのが見えてしまう）
	const float_t drawing = std::floor( frame.time * data_.boil_rate ) + data_.beat_count * 101.f;

	if ( drawing != data_.drawing )
	{
		data_.drawing = drawing;
		data_.wild = frame.beat_progress * frame.beat_progress;
	}

	for ( int n = 0; n < HandCamera::HAND_COUNT; ++n )
	{
		data_.hand_view[ n ] = hand_camera_.get_view( n );
	}

	data_.screen_width = static_cast< float_t >( graphics_manager_->get_screen_width() );
	data_.screen_height = static_cast< float_t >( graphics_manager_->get_screen_height() );

	constant_buffer_->update( & data_ );
	constant_buffer_->bind_to_all();
}

void StrokeRenderer::set_flow_step( int step, bool reset )
{
	// 1 フレームに何回か流す。前のフレームの絵の具を引き寄せるのと、絵の具を置き足すのは、最初の 1 回だけ
	StrokeConstantBufferData data = data_;
	data.flow_step = static_cast< float_t >( step );

	if ( reset )
	{
		data.repaint = 2.f;
	}
	else if ( step > 0 )
	{
		data.reproject = Matrix::identity();
		data.repaint = 0.f;
	}

	constant_buffer_->update( & data );
	constant_buffer_->bind_to_all();
}

void StrokeRenderer::render( StyleObjects& objects, const core::graphics::Texture* color, const core::graphics::Texture* normal_depth, int groups, ObjectLayer layer, bool is_opaque )
{
	graphics_manager_->set_input_layout( "stroke" );
	graphics_manager_->set_primitive_topology( core::graphics::PrimitiveTopology::POINT_LIST );

	struct DrawItem
	{
		const StrokeMesh* mesh;
		const core::graphics::ConstantBuffer* object_constant_buffer;
		std::size_t first;
		std::size_t count;
	};

	// 描く範囲を先に集める。近くて筆を分ける区画だけ、分ける版の幾何シェーダーで描く（分ける版は、分けない筆でも手間がかかる）。輪郭の線は別に描く
	// 水彩は、下の色に掛け合わせて重ねる（重なりの順によらない）ので、重ね方の違う版で描く
	static constexpr const char_t* OPAQUE_TECHNIQUES[] = { "|stroke", "|stroke_split", "|stroke_line" };
	static constexpr const char_t* WATERCOLOR_TECHNIQUES[] = { "|stroke_watercolor", "|stroke_split_watercolor", "|stroke_line_watercolor" };
	const bool is_watercolor = data_.medium > 0.5f && ! is_opaque;
	const auto& TECHNIQUES = is_watercolor ? WATERCOLOR_TECHNIQUES : OPAQUE_TECHNIQUES;
	std::vector< DrawItem > items[ std::size( OPAQUE_TECHNIQUES ) ];
	const Matrix view = graphics_manager_->get_frame_render_data()->data().view;

	CellView cell_view;
	const Matrix& projection = graphics_manager_->get_frame_render_data()->data().projection;
	cell_view.px = ( Vector( 1.f, 0.f, 0.f, 0.f ) * projection ).x();
	cell_view.py = ( Vector( 0.f, 1.f, 0.f, 0.f ) * projection ).y();
	cell_view.margin = 1.f + 2.f * data_.max_shift / data_.screen_height;
	cell_view.reach_x = std::sqrt( cell_view.px * cell_view.px + cell_view.margin * cell_view.margin );
	cell_view.reach_y = std::sqrt( cell_view.py * cell_view.py + cell_view.margin * cell_view.margin );

	objects.for_each_stroke_object( [&] ( const StrokeObject& object )
	{
		if ( ! object.mesh->get_surface() )
		{
			return;
		}

		const StrokeMesh& strokes = get_stroke_mesh( object.mesh, object.size );

		if ( ! strokes.vertex_buffer )
		{
			return;
		}

		const Matrix& world = object.world;
		const Matrix world_view = world * view;
		cell_view.origin = Vector( 0.f, 0.f, 0.f, 1.f ) * world_view;
		cell_view.axis_x = Vector( 1.f, 0.f, 0.f, 0.f ) * world_view;
		cell_view.axis_y = Vector( 0.f, 1.f, 0.f, 0.f ) * world_view;
		cell_view.axis_z = Vector( 0.f, 0.f, 1.f, 0.f ) * world_view;
		cell_view.scale = ( Vector( 1.f, 0.f, 0.f, 0.f ) * world ).length();
		cell_view.width_scale = cell_view.scale * cell_view.py * data_.screen_height * 0.5f / data_.width;
		const auto* object_constant_buffer = object.constant_buffer;

		for ( const auto& cell : strokes.cells )
		{
			bool needs_split = false;

			if ( ! is_cell_visible( cell, cell_view, needs_split ) )
			{
				continue;
			}

			auto& list = items[ cell.width <= 0.f || cell.is_run ? 2 : ( needs_split ? 1 : 0 ) ];

			// 続いている区画は 1 回で描く
			if ( ! list.empty() && list.back().object_constant_buffer == object_constant_buffer && list.back().first + list.back().count == cell.first )
			{
				list.back().count += cell.count;
			}
			else
			{
				list.push_back( { & strokes, object_constant_buffer, cell.first, cell.count } );
			}
		}
	}, layer );

	// 水彩のときに不透明の筆で描くなら、定数も不透明の値で描く（終わったら戻す）
	const bool is_medium_overridden = is_opaque && data_.medium > 0.5f;

	if ( is_medium_overridden )
	{
		StrokeConstantBufferData data = data_;
		data.medium = 0.f;
		constant_buffer_->update( & data );
	}

	for ( std::size_t n = 0; n < std::size( TECHNIQUES ); ++n )
	{
		if ( ! ( groups & ( n == 2 ? LINE : FILL ) ) )
		{
			continue;
		}

		graphics_manager_->render_technique( TECHNIQUES[ n ], [&]
	{
		constant_buffer_->bind_to_all();
		graphics_manager_->get_frame_drawing_render_data()->bind_to_all();	// 音の強さ（DrawingAccent）を読む

		color->bind_to_vs( core::graphics::shader_slot::texture::COLOR );
		color->bind_to_ps( core::graphics::shader_slot::texture::COLOR );
		normal_depth->bind_to_vs( core::graphics::shader_slot::texture::BRUSH_NORMAL_DEPTH );
		normal_depth->bind_to_ps( core::graphics::shader_slot::texture::BRUSH_NORMAL_DEPTH );

		const core::graphics::ConstantBuffer* bound = nullptr;

		for ( const auto& item : items[ n ] )
		{
			if ( item.object_constant_buffer != bound )
			{
				bound = item.object_constant_buffer;
				bound->bind_to_vs();
			}

			item.mesh->vertex_buffer->draw_range( item.first, item.count );
			graphics_manager_->count_draw();
		}
		} );
	}

	if ( is_medium_overridden )
	{
		constant_buffer_->update( & data_ );
		constant_buffer_->bind_to_all();
	}
}

} // namespace blue_sky::graphics::stroke