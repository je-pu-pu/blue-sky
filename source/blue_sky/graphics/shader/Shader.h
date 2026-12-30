#pragma once

#include "BaseShader.h"
#include <core/graphics/ShaderSlots.h>
#include <core/graphics/ConstantBuffer.h>
#include <common/enum_set.h>
#include <map>
#include <vector>
#include <functional>

namespace blue_sky::graphics::shader
{

/**
 * シェーダーの共通機能
 * 
 * 以下の情報を保持する
 *		入力レイアウト
 *		テクニック
 *		シェーダー固有の名前付きパラメータ
 * 
 * 定数バッファは使うかどうかに関わらず全ステージに結ぶ（必要なステージだけに結ぶと呼び出しは減るが、全シーンで FPS 60 が出ているので今は単純さを取る）。
 * テクスチャはピクセルシェーダーに結ぶ。ほかのステージで使うテクスチャは、各シェーダーの bind() で結ぶ（TessellationMatcapShader）
 */
template< typename ShaderType, int Slot = core::graphics::shader_slot::constant_buffer::GAME >
class Shader : public BaseShader
{
public:
	using InputLayout		= core::graphics::InputLayout;
	using EffectTechnique	= core::graphics::EffectTechnique;
	using ConstantBuffer	= core::graphics::ConstantBuffer;

	/**
	 * シェーダーステージ
	 */
	enum class ShaderStage
	{
		VS,
		HS,
		DS,
		CS,
		GS,
		PS,

		Max,
	};

	/// シェーダーステージの集合
	// using ShaderStageSet = common::enum_set< ShaderStage, static_cast< size_t >( ShaderStage::Max ) >;
	using ShaderStageSet = common::enum_set< ShaderStage, 32 >;

protected:
	RenderSetting render_setting_;

	std::map< string_t, size_t > int_index_map_;
	std::map< string_t, size_t > float_index_map_;
	std::map< string_t, size_t > vector_index_map_;
	std::map< string_t, size_t > color_index_map_;

	std::vector< int_t* > int_address_list_;
	std::vector< float_t* > float_address_list_;
	std::vector< Vector* > vector_address_list_;
	std::vector< Color* > color_address_list_;

	uint8_t* buffer_ = nullptr;
	std::unique_ptr< ConstantBuffer > constant_buffer_;

	std::vector< TextureSlot > textures_;	///< 管理しているテクスチャはハンドルで持ち、描くたびに引く（TextureSlot）

	ShaderStageSet shader_stage_set_;

	/// シェーダーステージ => そのシェーダーステージへ定数バッファをバインドする関数のマップ
	static inline const std::vector< std::function< void ( const ConstantBuffer& ) > > bind_function_list_ = {
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_vs(); } },
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_hs(); } },
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_ds(); } },
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_cs(); } },
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_gs(); } },
		{ [] ( const ConstantBuffer& constant_buffer ) { constant_buffer.bind_to_ps(); } },
	};

	/**
	 * シェーダーに対して設定できる固有のパラメータをセットアップする
	 * 
	 * @return パラメータの合計サイズ ( バイト数 )
	 */
	size_t setup_parameters()
	{
		if ( ! get_parameter_info_list() || get_parameter_info_list()->empty() )
		{
			return 0;
		}

		const auto& params = * get_parameter_info_list();

		std::size_t size = 0;

		for ( const auto& p : params )
		{
			size += p.offset;

			switch ( p.type )
			{
				case ParameterType::INT:	size += sizeof( int_t ); break;
				case ParameterType::FLOAT:	size += sizeof( float_t ); break;
				case ParameterType::VECTOR: size += sizeof( Vector ); break;
				case ParameterType::COLOR:  size += sizeof( Color ); break;
			}
		}

		delete [] buffer_;
		const std::size_t buffer_size = ConstantBuffer::get_aligned_size( size );	// 定数バッファへは 16 バイト単位で写すので、端数があっても読めるように
		buffer_ = new uint8_t[ buffer_size ];
		std::fill_n( buffer_, buffer_size, static_cast< uint8_t >( 0 ) );

		uint8_t* pointer = buffer_;

		for ( const auto& p : params )
		{
			pointer += p.offset;

			switch ( p.type )
			{
				case ParameterType::INT:
					int_address_list_.resize( int_index_map_.size() + 1 );
					int_address_list_[ int_index_map_.size() ] = reinterpret_cast< int_t* >( pointer );
					*int_address_list_[ int_index_map_.size() ] = static_cast< int_t >( p.default_value.value_or( 0 ) );
					int_index_map_[ p.name ] = int_index_map_.size();
					pointer += sizeof( int_t );
					break;
				case ParameterType::FLOAT:
					float_address_list_.resize( float_index_map_.size() + 1 );
					float_address_list_[ float_index_map_.size() ] = reinterpret_cast< float_t* >( pointer );
					*float_address_list_[ float_index_map_.size() ] = p.default_value.value_or( 0.f );
					float_index_map_[ p.name ] = float_index_map_.size();
					pointer += sizeof( float_t );
					break;
				case ParameterType::VECTOR:
					vector_address_list_.resize( vector_index_map_.size() + 1 );
					vector_address_list_[ vector_index_map_.size() ] = reinterpret_cast< Vector* >( pointer );

					if ( p.default_value )
					{
						auto v = p.default_value.value();
						*vector_address_list_[ vector_index_map_.size() ] = Vector( v, v, v );
					}
					
					vector_index_map_[ p.name ] = vector_index_map_.size();
					pointer += sizeof( Vector );
					break;
				case ParameterType::COLOR:
					color_address_list_.resize( color_index_map_.size() + 1 );
					color_address_list_[ color_index_map_.size() ] = reinterpret_cast< Color* >( pointer );
					
					if ( p.default_value )
					{
						auto v = p.default_value.value();
						*color_address_list_[ color_index_map_.size() ] = Color( v, v, v, 1.f );
					}

					color_index_map_[ p.name ] = color_index_map_.size();
					pointer += sizeof( Color );
					break;
			}
		}

		return size;
	}

public:
	Shader( GraphicsManager* graphics_manager, const char_t* input_layout_name, const char_t* effect_technique_name, ShaderStageSet sss )
		: BaseShader( graphics_manager )
		, render_setting_( graphics_manager, input_layout_name, effect_technique_name )
		, shader_stage_set_( sss )
	{
		auto n = setup_parameters();

		if ( n > 0 )
		{
			constant_buffer_ = get_graphics_manager()->create_constant_buffer( n, Slot );
		}
	}

	/// コピーは GraphicsManager を引き継ぐ
	Shader( const Shader& s )
		: BaseShader( s )
		, render_setting_( s.render_setting_ )
		, shader_stage_set_( s.shader_stage_set_ )
	{
		auto n = setup_parameters();

		if ( n > 0 )
		{
			constant_buffer_ = get_graphics_manager()->create_constant_buffer( n, Slot );
		}
	}

	~Shader()
	{
		delete [] buffer_;
	}

	const ParameterInfoList* get_parameter_info_list() const override { return & ShaderType::parameter_info_list; }

	void reload() override
	{
		render_setting_.reload();
	}

	/**
	 * パラメータ名を指定して整数を取得する
	 * 
	 * @param name パラメータ名
	 * @return 整数
	 */
	int_t get_int( const char* name ) const override
	{
		auto i = int_index_map_.find( name );

		if ( i == int_index_map_.end() )
		{
			return 0;
		}

		return * int_address_list_[ i->second ];
	}

	/**
	 * パラメータ名を指定して整数を設定する
	 * 
	 * @param name パラメータ名
	 * @param value 設定する整数
	 */
	void set_int( const char* name, int_t value ) override
	{
		auto i = int_index_map_.find( name );

		if ( i == int_index_map_.end() )
		{
			return;
		}

		* int_address_list_[ i->second ] = value;
	}

	/**
	 * パラメータ名を指定して実数を取得する
	 * 
	 * @param name パラメータ名
	 * @return 実数
	 */
	float_t get_float( const char* name ) const override
	{
		auto i = float_index_map_.find( name );

		if ( i == float_index_map_.end() )
		{
			return 0.f;
		}

		return * float_address_list_[ i->second ];
	}

	/**
	 * パラメータ名を指定して実数を設定する
	 * 
	 * @param name パラメータ名
	 * @param value 設定する実数
	 */
	void set_float( const char* name, float_t value ) override
	{
		auto i = float_index_map_.find( name );

		if ( i == float_index_map_.end() )
		{
			return;
		}

		* float_address_list_[ i->second ] = value;
	}

	/**
	 * パラメータ名を指定して色を取得する
	 * 
	 * @param name パラメータ名
	 * @return 色
	 */
	Color get_color( const char* name ) const override
	{
		auto i = color_index_map_.find( name );

		if ( i == color_index_map_.end() )
		{
			return Color::Black;
		}

		return *color_address_list_[ i->second ];
	}

	/**
	 * パラメータ名を指定して色を設定する
	 * 
	 * @param name パラメータ名
	 * @param color 設定する色
	 */
	void set_color( const char* name, const Color& color ) override
	{
		auto i = color_index_map_.find( name );

		if ( i == color_index_map_.end() )
		{
			return;
		}

		*color_address_list_[ i->second ] = color;
	}

	Texture* get_texture_at( uint_t n ) override
	{
		return  n < textures_.size() ? resolve_texture( textures_[ n ] ) : nullptr;
	}
	
	const Texture* get_texture_at( uint_t n ) const override
	{
		return  n < textures_.size() ? resolve_texture( textures_[ n ] ) : nullptr;
	}

	void set_texture_at( uint_t n , Texture* t ) override
	{
		if ( n >= textures_.size() )
		{
			textures_.resize( n + 1 );
		}

		textures_[ n ].set( * get_graphics_manager(), t );
	}

	/**
	 * GPU メモリを更新する
	 */
	void update() const override
	{
		if ( constant_buffer_ )
		{
			constant_buffer_->update( buffer_ );
		}
	}

	/**
	 * 定数バッファとテクスチャを必要なシェーダーステージで使えるようにバインドする
	 */
	void bind() const override
	{
		// 定数バッファを必要なシェーダーにバインドする
		if ( constant_buffer_ )
		{
			for ( size_t n = 0; n < bind_function_list_.size(); n++ )
			{
				if ( shader_stage_set_.test( static_cast< ShaderStage >( n ) ) )
				{
					bind_function_list_[ n ]( * constant_buffer_ );
				}
			}
		}

		// テクスチャを必要なシェーダーにバインドする
		for ( size_t n = 0; n < textures_.size(); n++ )
		{
			bind_texture_to_ps( textures_[ n ], static_cast< uint_t >( n ) );
		}
	}

	/**
	 * 描画する
	 */
	void render( const Mesh* mesh, uint_t n ) const override
	{
		for ( const auto& t : textures_ )
		{
			if ( is_texture_lost( t ) )
			{
				return;
			}
		}

		get_graphics_manager()->set_input_layout( render_setting_.get_input_layout() );
		get_graphics_manager()->set_primitive_topology( PrimitiveTopology::TRIANGLE_LIST );
		get_graphics_manager()->render_technique( render_setting_.get_effect_technique(), [=] { bind(); mesh->render( n ); } );
	}
};

} // namespace blue_sky::graphics::shader
