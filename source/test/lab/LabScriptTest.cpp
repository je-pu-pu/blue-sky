#include "pch.h"

// 表現の実験室の main.lua（blue_sky/lab/LabScript）のテスト

#include <blue_sky/lab/LabScript.h>

#include <string>

namespace
{

using blue_sky::lab::LabScript;

bool contains( const std::string& s, const std::string& part ) { return s.find( part ) != std::string::npos; }

/// 呼ばれた値を覚える関数 record を持つ表現
struct Fixture
{
	double recorded = 0.0;
	LabScript script;

	explicit Fixture( const std::string& source )
		: script( source, "main.lua", [this] ( sol::state& lua )
		{
			lua.set_function( "record", [this] ( double v ) { recorded = v; } );
			lua.set_function( "fail", [] { throw std::runtime_error( "モデルが無い" ); } );
		} )
	{
		script.setup();
	}
};

} // namespace

TEST( LabScriptTest, ReadsTitleAndParametersInWrittenOrder )
{
	Fixture f( "title = \"風船\"\nparams = { split = { \"分割数\", 1, 32, 8 }, push = { \"押し出す量\", 0, 4, 0.5 }, lines = { \"線\", true }, a = { \"最後\", 0, 1, 0 } }" );

	EXPECT_EQ( f.script.get_error(), "" );
	EXPECT_EQ( f.script.get_title(), "風船" );

	const auto& p = f.script.get_parameters();
	ASSERT_EQ( p.size(), 4u );
	EXPECT_EQ( p[ 0 ].name, "split" );
	EXPECT_EQ( p[ 0 ].label, "分割数" );
	EXPECT_EQ( p[ 0 ].min, 1.f );
	EXPECT_EQ( p[ 0 ].max, 32.f );
	EXPECT_EQ( p[ 0 ].value, 8.f );
	EXPECT_EQ( p[ 1 ].name, "push" );
	EXPECT_EQ( p[ 2 ].kind, LabScript::Parameter::Kind::FLAG );
	EXPECT_EQ( p[ 2 ].value, 1.f );
	EXPECT_EQ( p[ 3 ].name, "a" );
}

TEST( LabScriptTest, PassesCurrentValuesAndMath )
{
	Fixture f( "params = { x = { \"値\", 0, 10, 4 } }\nfunction setup() record( params.x ) end\nfunction update( dt ) record( math.sqrt( params.x ) + dt ) end" );
	EXPECT_EQ( f.recorded, 4.0 );

	f.script.get_parameters()[ 0 ].value = 9.f;
	f.script.update( 0.5f );
	EXPECT_EQ( f.recorded, 3.5 );
}

TEST( LabScriptTest, TellsWhereItIsWrong )
{
	EXPECT_TRUE( contains( Fixture( "x = 1\nif then" ).script.get_error(), "main.lua:2:" ) );				// 書き方の誤り
	EXPECT_TRUE( contains( Fixture( "function setup()\n\nnothing()\nend" ).script.get_error(), "main.lua:3:" ) );	// 無い関数

	const auto error = Fixture( "function setup()\nfail()\nend" ).script.get_error();		// C++ の関数が投げた例外にも、行が付く
	EXPECT_TRUE( contains( error, "main.lua:2:" ) ) << error;
	EXPECT_TRUE( contains( error, "モデルが無い" ) ) << error;

	EXPECT_TRUE( contains( Fixture( "params = { x = { 1, 2 } }" ).script.get_error(), "params の x" ) );
}

TEST( LabScriptTest, StopsAfterError )
{
	Fixture f( "n = 0\nfunction update() n = n + 1 record( n ) if n == 2 then nothing() end end" );

	for ( int i = 0; i < 5; i++ ) { f.script.update( 0.f ); }

	EXPECT_EQ( f.recorded, 2.0 );
	EXPECT_NE( f.script.get_error(), "" );
}

TEST( LabScriptTest, StopsEndlessLoop )
{
	EXPECT_TRUE( contains( Fixture( "function setup() while true do end end" ).script.get_error(), "終わらない" ) );
}

TEST( LabScriptTest, InheritsValuesUnlessTheRangeIsRewritten )
{
	Fixture old( "params = { a = { \"a\", 0, 10, 1 }, b = { \"b\", 0, 10, 1 } }" );
	old.script.get_parameters()[ 0 ].value = 5.f;
	old.script.get_parameters()[ 1 ].value = 5.f;

	Fixture f( "params = { a = { \"a\", 0, 10, 1 }, b = { \"b\", 0, 10, 2 } }" );
	f.script.inherit_values( old.script.get_parameters() );

	EXPECT_EQ( f.script.get_parameters()[ 0 ].value, 5.f );
	EXPECT_EQ( f.script.get_parameters()[ 1 ].value, 2.f );		// 初期値を書き換えた
}

TEST( LabScriptTest, EachScriptHasItsOwnVariables )
{
	Fixture a( "x = 7" );
	Fixture b( "function setup() record( x or -1 ) end" );

	EXPECT_EQ( b.recorded, -1.0 );
}

TEST( LabScriptTest, ReadsChoices )
{
	Fixture f( "params = { model = { \"モデル\", { \"goal\", \"robot\" }, \"robot\" }, pen = { \"筆\", { \"丸\", \"草\" } } }\nfunction update() record( #params.model + #params.pen * 100 ) end" );
	auto& p = f.script.get_parameters();

	ASSERT_EQ( p.size(), 2u ) << f.script.get_error();
	EXPECT_EQ( p[ 0 ].kind, LabScript::Parameter::Kind::CHOICE );
	EXPECT_EQ( p[ 0 ].choices, ( std::vector< std::string > { "goal", "robot" } ) );
	EXPECT_EQ( p[ 0 ].value, 1.f );
	EXPECT_EQ( p[ 1 ].value, 0.f );			// 初めの値を省くと、先頭

	f.script.update( 0.f );
	EXPECT_EQ( f.recorded, 5 + 300 );		// "robot" と "丸"（UTF-8 で 3 バイト）

	p[ 0 ].value = 0.f;
	f.script.update( 0.f );
	EXPECT_EQ( f.recorded, 4 + 300 );

	EXPECT_TRUE( contains( Fixture( "params = { x = { \"値\", { \"a\" }, \"b\" } }" ).script.get_error(), "params の x" ) );	// 一覧に無い初期値
	EXPECT_TRUE( contains( Fixture( "params = { x = { \"値\", { } } }" ).script.get_error(), "params の x" ) );				// 空の一覧
}

TEST( LabScriptTest, TellsButtonOnce )
{
	Fixture f( "params = { clear = { \"全部消す\" } }\nn = 0\nfunction update() if params.clear then n = n + 1 end record( n ) end" );
	auto& p = f.script.get_parameters();

	ASSERT_EQ( p.size(), 1u ) << f.script.get_error();

	f.script.update( 0.f );
	EXPECT_EQ( f.recorded, 0.0 );

	p[ 0 ].value = 1.f;
	f.script.update( 0.f );
	f.script.update( 0.f );
	EXPECT_EQ( f.recorded, 1.0 );
}
