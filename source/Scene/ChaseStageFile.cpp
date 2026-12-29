#include "ChaseStageFile.h"

#include <common/exception.h>

#include <toml++/toml.hpp>

#include <fstream>
#include <set>
#include <sstream>
#include <tuple>

namespace blue_sky::chase_stage
{

namespace
{

using Side = detail::Side;

constexpr int FORMAT_VERSION = 1;
constexpr int cell_count = 7;
constexpr int max_level = 6;

template< typename T >
using Name = std::pair< const char*, T >;

constexpr Name< bool > AXES[] = { { "x", true }, { "z", false } };
constexpr Name< Side > SIDES[] = { { "north", Side::North }, { "east", Side::East }, { "south", Side::South }, { "west", Side::West } };
constexpr Name< Side > COURT_SIDES[] = { { "east", Side::East }, { "west", Side::West } };
constexpr Name< Skin > WALL_SKINS[] = { { "facade", Skin::Facade }, { "brick", Skin::Auto } };
constexpr Name< Paint > PAINTS[] = {
	{ "south_west", Paint::SouthWest }, { "south_east", Paint::SouthEast }, { "north_east", Paint::NorthEast }, { "north_west", Paint::NorthWest }, { "center", Paint::Center },
	{ "cover", Paint::Cover }, { "iron", Paint::Iron }, { "doorway", Paint::Doorway }, { "chimney", Paint::Chimney }, { "courtyard", Paint::Courtyard } };
constexpr Name< Skin > SKINS[] = {
	{ "auto", Skin::Auto }, { "facade", Skin::Facade }, { "tin", Skin::Tin }, { "cardboard", Skin::Cardboard }, { "glass", Skin::Glass }, { "metal", Skin::Metal }, { "lamp", Skin::Lamp }, { "unit", Skin::Unit },
	{ "block", Skin::Block }, { "cloth_red", Skin::ClothRed }, { "cloth_white", Skin::ClothWhite }, { "cloth_yellow", Skin::ClothYellow } };
constexpr Name< RobotKind > PATROL_KINDS[] = { { "gunner", RobotKind::Gunner }, { "catcher", RobotKind::Catcher } };
constexpr Name< HideoutKind > HIDEOUT_KINDS[] = { { "bin", HideoutKind::Bin }, { "boxes", HideoutKind::Boxes }, { "tin", HideoutKind::Tin }, { "car", HideoutKind::Car } };
constexpr Name< StageFile::ObstacleKind > OBSTACLE_KINDS[] = { { "crates", StageFile::ObstacleKind::Crates }, { "concrete", StageFile::ObstacleKind::Concrete }, { "bricks", StageFile::ObstacleKind::Bricks }, { "units", StageFile::ObstacleKind::Units } };
constexpr Name< StageFile::BoxKind > BOX_KINDS[] = { { "crate", StageFile::BoxKind::Crate }, { "low_wall", StageFile::BoxKind::LowWall }, { "chimney", StageFile::BoxKind::Chimney }, { "unit", StageFile::BoxKind::Unit } };
constexpr Name< Pickup::Kind > PICKUP_KINDS[] = { { "stone", Pickup::Kind::Stone }, { "firework", Pickup::Kind::Firework }, { "smoke", Pickup::Kind::Smoke }, { "umbrella", Pickup::Kind::Umbrella } };
constexpr Name< Prop::Kind > PROP_KINDS[] = { { "closed_umbrella", Prop::Kind::ClosedUmbrella }, { "open_umbrella", Prop::Kind::OpenUmbrella }, { "pot", Prop::Kind::Pot }, { "can", Prop::Kind::Can }, { "slingshot", Prop::Kind::Slingshot }, { "firework", Prop::Kind::Firework } };

std::optional< float > to_number( const toml::node& node )
{
	if ( const auto* i = node.as_integer() )        { return static_cast< float >( i->get() ); }
	if ( const auto* f = node.as_floating_point() ) { return static_cast< float >( f->get() ); }
	return std::nullopt;
}

/// 数の並び（count 個ちょうど）
std::optional< std::vector< float > > to_numbers( const toml::node& node, std::size_t count )
{
	const auto* a = node.as_array();
	if ( ! a || a->size() != count ) { return std::nullopt; }
	std::vector< float > values;
	for ( const auto& v : * a ) { if ( const auto n = to_number( v ) ) { values.push_back( * n ); } else { return std::nullopt; } }
	return values;
}

struct Log
{
	std::string file_name;
	std::vector< std::string >& warnings;

	void warn( const toml::node& at, const std::string& message ) { warnings.push_back( file_name + ":" + std::to_string( at.source().begin.line ) + ": " + message ); }
};

/// 項目 1 つ（{ … }）を読む。足りない・読めないキーがあれば is_valid が false になり、読まなかったキーは最後に知らせる
class Row
{
public:
	Row( const toml::table& table, Log& log ) : table_( table ), log_( log ) { }

	bool is_valid() const { return is_valid_; }
	bool has( const char* key ) const { return table_.contains( key ); }

	void fail( const std::string& message )
	{
		log_.warn( table_, message + "。この項目を飛ばします" );
		is_valid_ = false;
	}

	/// 必ず要る値
	float number( const char* key ) { return read( key, "数", [] ( const toml::node& n ) { return to_number( n ); } ).value_or( 0.f ); }
	std::vector< float > numbers( const char* key, std::size_t count ) { return read( key, std::to_string( count ) + " 個の数の並び", [&] ( const toml::node& n ) { return to_numbers( n, count ); } ).value_or( std::vector< float >( count, 0.f ) ); }
	int whole( const char* key, int low, int high ) { return read( key, whole_text( low, high ), [&] ( const toml::node& n ) { return to_whole( n, low, high ); } ).value_or( low ); }

	template< typename T, std::size_t N >
	T one_of( const char* key, const Name< T > ( & names )[ N ] )
	{
		std::string text = "次のどれか : ";
		for ( const auto& n : names ) { text += std::string( n.first ) + ( &n == &names[ N - 1 ] ? "" : "・" ); }
		return read( key, text, [&] ( const toml::node& node ) -> std::optional< T >
		{
			const auto value = node.value< std::string >();
			for ( const auto& n : names ) { if ( value && * value == n.first ) { return n.second; } }
			return std::nullopt;
		} ).value_or( names[ 0 ].second );
	}

	/// 省ける値
	float number( const char* key, float value ) { return has( key ) ? number( key ) : value; }
	int whole( const char* key, int low, int high, int value ) { return has( key ) ? whole( key, low, high ) : value; }
	template< typename T, std::size_t N > T one_of( const char* key, const Name< T > ( & names )[ N ], T value ) { return has( key ) ? one_of( key, names ) : value; }
	bool flag( const char* key, bool value ) { return has( key ) ? read( key, "true か false", [] ( const toml::node& n ) { return n.value_exact< bool >(); } ).value_or( value ) : value; }

	/// 数の並びの並び（[ [ 1, 2 ], [ 3, 4 ] ]）
	std::vector< std::vector< float > > number_lists( const char* key, std::size_t count )
	{
		return read( key, std::to_string( count ) + " 個の数の並びを、1 つ以上", [&] ( const toml::node& n ) -> std::optional< std::vector< std::vector< float > > >
		{
			const auto* a = n.as_array();
			if ( ! a || a->empty() ) { return std::nullopt; }
			std::vector< std::vector< float > > lists;
			for ( const auto& v : * a ) { if ( auto l = to_numbers( v, count ) ) { lists.push_back( std::move( * l ) ); } else { return std::nullopt; } }
			return lists;
		} ).value_or( std::vector< std::vector< float > >() );
	}

	/// 中の項目（表の並び）
	template< typename F >
	void rows( const char* key, F&& f )
	{
		const auto* node = table_.get( key );
		if ( ! node ) { return; }
		used_.insert( key );
		const auto* a = node->as_array();
		if ( ! a ) { log_.warn( * node, std::string( key ) + " は [ { … }, { … } ] の形で書きます。飛ばします" ); return; }
		for ( const auto& v : * a ) { read_row( key, v, f ); }
	}

	/// 中の項目（表 1 つ）
	template< typename F >
	void row( const char* key, F&& f )
	{
		used_.insert( key );
		if ( const auto* node = table_.get( key ) ) { read_row( key, * node, f ); }
	}

	/// 整数の並び（1〜max_count 個）
	std::vector< int > wholes( const char* key, std::size_t max_count, int low, int high )
	{
		return read( key, whole_text( low, high ) + "を、1〜" + std::to_string( max_count ) + " 個並べた形", [&] ( const toml::node& n ) -> std::optional< std::vector< int > >
		{
			const auto* a = n.as_array();
			if ( ! a || a->empty() || a->size() > max_count ) { return std::nullopt; }
			std::vector< int > values;
			for ( const auto& v : * a ) { if ( const auto w = to_whole( v, low, high ) ) { values.push_back( * w ); } else { return std::nullopt; } }
			return values;
		} ).value_or( std::vector< int >() );
	}

	std::string text( const char* key ) { return read( key, "文字列", [] ( const toml::node& n ) { return n.value_exact< std::string >(); } ).value_or( "" ); }

	void finish()
	{
		for ( const auto& [ key, value ] : table_ ) { if ( ! used_.contains( std::string( key.str() ) ) ) { log_.warn( value, "知らないキー " + std::string( key.str() ) + " を飛ばします" ); } }
	}

private:
	const toml::table& table_;
	Log& log_;
	std::set< std::string > used_;
	bool is_valid_ = true;

	template< typename F >
	void read_row( const char* key, const toml::node& node, F&& f )
	{
		const auto* t = node.as_table();
		if ( ! t ) { log_.warn( node, std::string( key ) + " の中は { … } の形で書きます。飛ばします" ); return; }
		Row row( * t, log_ );
		f( row );
		row.finish();
	}

	static std::string whole_text( int low, int high ) { return std::to_string( low ) + "〜" + std::to_string( high ) + " の整数"; }
	static std::optional< int > to_whole( const toml::node& n, int low, int high )
	{
		const auto v = n.value_exact< std::int64_t >();
		if ( ! v || * v < low || * v > high ) { return std::nullopt; }
		return static_cast< int >( * v );
	}

	template< typename F >
	auto read( const char* key, const std::string& expected, F&& f ) -> decltype( f( std::declval< const toml::node& >() ) )
	{
		used_.insert( key );
		const auto* node = table_.get( key );
		if ( ! node ) { fail( std::string( key ) + " がありません（" + expected + "）" ); return std::nullopt; }
		auto value = f( * node );
		if ( ! value ) { log_.warn( * node, std::string( key ) + " の書き方が違います（" + expected + "）。この項目を飛ばします" ); is_valid_ = false; }
		return value;
	}
};

Point to_point( const std::vector< float >& v ) { return { v[ 0 ], v[ 1 ], v[ 2 ] }; }

float to_radian( float degree ) { return degree * 3.14159265f / 180.f; }

/// その建物に、その階の屋根があるか（中庭のある建物は 1 階だけ）
bool has_level( const StageFile::Building& b, int level ) { return b.court ? level == 1 : std::find( b.levels.begin(), b.levels.end(), level ) != b.levels.end(); }

/// [ 小さい x, 小さい z, 大きい x, 大きい z ]
Rect read_rect( Row& row )
{
	const auto v = row.numbers( "rect", 4 );
	if ( row.is_valid() && ( v[ 0 ] >= v[ 2 ] || v[ 1 ] >= v[ 3 ] ) ) { row.fail( "rect は [ 西, 南, 東, 北 ] の順に書きます" ); }
	return { v[ 0 ], v[ 1 ], v[ 2 ], v[ 3 ] };
}

std::pair< int, int > read_cell( Row& row, const char* key )
{
	const auto v = row.numbers( key, 2 );
	const auto is_cell = [] ( float c ) { return c == std::floor( c ) && c >= 0.f && c < cell_count; };
	if ( row.is_valid() && ( ! is_cell( v[ 0 ] ) || ! is_cell( v[ 1 ] ) ) ) { row.fail( std::string( key ) + " は、0〜6 の整数 2 つ [ 西から, 南から ] で書きます" ); }
	return { static_cast< int >( v[ 0 ] ), static_cast< int >( v[ 1 ] ) };
}

template< typename T >
void add_if_valid( const Row& row, std::vector< T >& list, T&& value ) { if ( row.is_valid() ) { list.push_back( std::move( value ) ); } }

void read_building( Row& row, StageFile& f )
{
	StageFile::Building b;
	std::tie( b.cell_x, b.cell_z ) = read_cell( row, "cell" );
	b.paint = row.one_of( "wall", PAINTS );
	b.skin = row.one_of( "skin", WALL_SKINS );

	if ( row.has( "court" ) ) { b.court = row.one_of( "court", COURT_SIDES ); }
	else
	{
		b.levels = row.wholes( "levels", 3, 1, max_level );
		b.along_x = row.one_of( "along", AXES, true );
		row.rows( "halls", [&] ( Row& h )
		{
			StageFile::Hall hall{ h.whole( "floor", 0, max_level - 1 ), h.one_of( "along", AXES ), h.number( "offset", 0.f ) };
			add_if_valid( h, b.halls, std::move( hall ) );
		} );
	}
	row.row( "stairs", [&] ( Row& s )
	{
		const StageFile::Stairs stairs{ s.one_of( "side", SIDES ), s.number( "shift", 0.2f ) };
		if ( s.is_valid() ) { b.stairs = stairs; }
	} );
	if ( ! row.is_valid() ) { return; }

	auto is_plaza = [] ( int c ) { return c >= 2 && c <= 4; };
	if ( b.cell_x == 0 && b.cell_z == 0 ) { row.fail( "[ 0, 0 ] の区画は開始の塔なので、建物を置けません" ); }
	else if ( is_plaza( b.cell_x ) && is_plaza( b.cell_z ) ) { row.fail( "真ん中の 3 × 3 の区画は広場なので、建物を置けません" ); }
	else if ( std::any_of( f.buildings.begin(), f.buildings.end(), [&] ( const auto& o ) { return o.cell_x == b.cell_x && o.cell_z == b.cell_z; } ) ) { row.fail( "同じ区画に、もう建物があります" ); }
	else if ( b.stairs && ! has_level( b, 1 ) ) { row.fail( "stairs は、1 階の屋根がある建物にだけ付けられます" ); }
	add_if_valid( row, f.buildings, std::move( b ) );
}

void read_group( Row& row, StageFile& f )
{
	StageFile::Group g;
	g.name = row.text( "name" );
	row.rows( "block", [&] ( Row& b )
	{
		const Rect rect = read_rect( b );
		const auto y = b.numbers( "y", 2 );
		const bool is_solid = b.flag( "solid", false );
		Block block{ rect, y[ 0 ], y[ 1 ], b.one_of( "paint", PAINTS ), is_solid, is_solid && y[ 0 ] < 0.05f, b.one_of( "skin", SKINS, Skin::Auto ), b.flag( "visible", true ) };
		if ( b.is_valid() && y[ 0 ] >= y[ 1 ] ) { b.fail( "y は [ 下, 上 ] の順に書きます" ); }
		add_if_valid( b, g.blocks, std::move( block ) );
	} );
	row.rows( "strip", [&] ( Row& b )
	{
		const Point from = to_point( b.numbers( "from", 3 ) ), to = to_point( b.numbers( "to", 3 ) );
		Rail bar{ from, to, 0.05f, 0.05f, 0.04f };                                                    // 骨
		if ( b.has( "skin" ) || b.has( "width" ) ) { bar = Rail{ from, to, b.number( "width" ), 0.02f, 0.f, Paint::Cover, b.one_of( "skin", SKINS ) }; }    // 張った布
		add_if_valid( b, g.strips, std::move( bar ) );
	} );
	row.rows( "prop", [&] ( Row& b )
	{
		Prop prop{ to_point( b.numbers( "at", 3 ) ), b.one_of( "kind", PROP_KINDS ), to_radian( b.number( "yaw", 0.f ) ) };
		add_if_valid( b, g.props, std::move( prop ) );
	} );
	row.rows( "light", [&] ( Row& b )
	{
		const Point at = to_point( b.numbers( "at", 3 ) );
		const auto color = b.numbers( "color", 3 );
		Light light{ at, at, color[ 0 ], color[ 1 ], color[ 2 ], b.number( "radius" ), b.flag( "is_fed_by_item", false ) };
		add_if_valid( b, g.lights, std::move( light ) );
	} );
	row.rows( "pickup", [&] ( Row& b )
	{
		Pickup pickup{ to_point( b.numbers( "at", 3 ) ), b.one_of( "kind", PICKUP_KINDS ) };
		add_if_valid( b, g.pickups, std::move( pickup ) );
	} );
	add_if_valid( row, f.groups, std::move( g ) );
}

/// 置く場所（真ん中の x・z）と階
struct Place { float x, z; int floor; };
Place read_place( Row& row )
{
	const auto at = row.numbers( "at", 2 );
	return { at[ 0 ], at[ 1 ], row.whole( "floor", 0, max_level, 0 ) };
}

void read_all( Row& row, StageFile& f )
{
	f.gate_time = row.number( "gate_time", f.gate_time );
	f.alarm_radius = row.number( "alarm_radius", f.alarm_radius );
	f.decoration_seed = static_cast< std::uint32_t >( row.whole( "decoration_seed", 0, 2147483647, 1 ) );
	row.row( "gate", [&] ( Row& g ) { f.north_gate = g.number( "north_x" ); f.east_gate = g.number( "east_z" ); f.west_gate = g.number( "west_z" ); } );

	row.rows( "building", [&] ( Row& b ) { read_building( b, f ); } );
	row.rows( "kiosk", [&] ( Row& k )
	{
		const auto at = k.numbers( "at", 2 );
		StageFile::Kiosk kiosk{ at[ 0 ], at[ 1 ], k.whole( "level", 1, 2, 1 ), k.one_of( "wall", PAINTS ), k.one_of( "stairs", SIDES ) };
		add_if_valid( k, f.kiosks, std::move( kiosk ) );
	} );
	row.rows( "bridge", [&] ( Row& b )
	{
		StageFile::Bridge bridge{ b.one_of( "along", AXES ), b.whole( "alley", 0, cell_count - 2 ), b.number( "at" ), b.whole( "level", 1, max_level ) };
		add_if_valid( b, f.bridges, std::move( bridge ) );
	} );

	row.rows( "patrol", [&] ( Row& p )
	{
		StageFile::Patrol patrol{ p.one_of( "kind", PATROL_KINDS ), p.whole( "floor", 0, max_level, 0 ), {} };
		for ( const auto& v : p.number_lists( "points", 2 ) ) { patrol.points.push_back( { v[ 0 ], v[ 1 ] } ); }
		if ( p.is_valid() && patrol.points.size() < 2 ) { p.fail( "points は 2 つ以上要ります" ); }
		add_if_valid( p, f.patrols, std::move( patrol ) );
	} );
	row.rows( "sentry", [&] ( Row& s )
	{
		StageFile::Sentry sentry;
		std::tie( sentry.cell_x, sentry.cell_z ) = read_cell( s, "cell" );
		sentry.level = s.whole( "level", 1, max_level );
		for ( const auto& v : s.number_lists( "posts", 4 ) ) { sentry.posts.push_back( { v[ 0 ], v[ 1 ], v[ 2 ], v[ 3 ] } ); }
		if ( s.is_valid() && std::none_of( f.buildings.begin(), f.buildings.end(), [&] ( const auto& b ) { return b.cell_x == sentry.cell_x && b.cell_z == sentry.cell_z && has_level( b, sentry.level ); } ) ) { s.fail( "その区画に、その階の屋根がありません" ); }
		add_if_valid( s, f.sentries, std::move( sentry ) );
	} );
	row.rows( "gatekeeper", [&] ( Row& g )
	{
		const Place at = read_place( g );
		StageFile::Gatekeeper keeper{ at.x, at.z, at.floor, g.number( "view", 45.f ), {} };
		for ( const auto& v : g.number_lists( "looks", 2 ) ) { keeper.looks.push_back( { v[ 0 ], v[ 1 ] } ); }
		add_if_valid( g, f.gatekeepers, std::move( keeper ) );
	} );

	row.rows( "bell", [&] ( Row& b )
	{
		const auto wall = b.numbers( "wall", 2 );
		StageFile::WallBell bell{ wall[ 0 ], wall[ 1 ], b.number( "y" ), b.one_of( "facing", SIDES ) };
		add_if_valid( b, f.bells, std::move( bell ) );
	} );
	row.rows( "bottle_shelf", [&] ( Row& b )
	{
		const auto wall = b.numbers( "wall", 2 );
		StageFile::BottleShelf shelf{ wall[ 0 ], wall[ 1 ], b.number( "y" ), b.one_of( "facing", SIDES ), b.whole( "count", 1, 20 ) };
		add_if_valid( b, f.bottle_shelves, std::move( shelf ) );
	} );
	row.rows( "zipline", [&] ( Row& z )
	{
		const auto from = z.numbers( "from", 2 ), to = z.numbers( "to", 2 );
		StageFile::Slide slide{ from[ 0 ], from[ 1 ], to[ 0 ], to[ 1 ], z.whole( "from_floor", 1, max_level ), z.whole( "to_floor", 0, max_level ) };
		if ( z.is_valid() && slide.to_floor >= slide.from_floor ) { z.fail( "滑車は、高い階から低い階へ渡します" ); }
		add_if_valid( z, f.ziplines, std::move( slide ) );
	} );
	row.rows( "noisy_floor", [&] ( Row& n ) { Rect rect = read_rect( n ); add_if_valid( n, f.noisy_floors, std::move( rect ) ); } );
	row.rows( "floor_switch", [&] ( Row& n ) { Rect rect = read_rect( n ); add_if_valid( n, f.floor_switches, std::move( rect ) ); } );

	row.rows( "hideout", [&] ( Row& h )
	{
		const auto kind = h.one_of( "kind", HIDEOUT_KINDS );
		const float usual = kind == HideoutKind::Bin ? 1.f : kind == HideoutKind::Tin ? 1.05f : 2.6f;
		const Place at = read_place( h );
		StageFile::HidingPlace hideout{ kind, at.x, at.z, at.floor, h.one_of( "facing", SIDES ), h.number( "width", usual ) };
		add_if_valid( h, f.hideouts, std::move( hideout ) );
	} );
	row.rows( "obstacle", [&] ( Row& o )
	{
		const Place at = read_place( o );
		const auto size = o.numbers( "size", 2 );
		StageFile::Obstacle obstacle{ o.one_of( "kind", OBSTACLE_KINDS ), at.x, at.z, size[ 0 ], size[ 1 ], at.floor };
		add_if_valid( o, f.obstacles, std::move( obstacle ) );
	} );
	row.rows( "box", [&] ( Row& o )
	{
		const Place at = read_place( o );
		const auto size = o.numbers( "size", 2 );
		StageFile::Box box{ o.one_of( "kind", BOX_KINDS ), at.x, at.z, size[ 0 ], size[ 1 ], at.floor };
		add_if_valid( o, f.boxes, std::move( box ) );
	} );
	row.rows( "stall", [&] ( Row& s )
	{
		const auto at = s.numbers( "at", 2 );
		StageFile::Stall stall{ at[ 0 ], at[ 1 ], s.one_of( "along", AXES ), s.one_of( "cloth", SKINS ) };
		add_if_valid( s, f.stalls, std::move( stall ) );
	} );
	row.rows( "can", [&] ( Row& c )
	{
		const Place at = read_place( c );
		add_if_valid( c, f.cans, StageFile::Spot{ at.x, at.z, at.floor } );
	} );
	row.rows( "pot", [&] ( Row& p )
	{
		const auto at = p.numbers( "at", 2 );
		StageFile::WindowPot pot{ at[ 0 ], at[ 1 ], p.one_of( "facing", SIDES ) };
		add_if_valid( p, f.pots, std::move( pot ) );
	} );
	row.rows( "pickup", [&] ( Row& p )
	{
		const Place at = read_place( p );
		StageFile::Item item{ p.one_of( "kind", PICKUP_KINDS ), at.x, at.z, at.floor };
		add_if_valid( p, f.pickups, std::move( item ) );
	} );
	row.rows( "group", [&] ( Row& g ) { read_group( g, f ); } );
}

} // namespace

StageFile parse_stage_file( const std::string& text, const std::string& file_name )
{
	toml::table root;
	try { root = toml::parse( text, file_name ); }
	catch ( const toml::parse_error& e ) { COMMON_THROW_EXCEPTION_MESSAGE( file_name + ":" + std::to_string( e.source().begin.line ) + ": TOML の文法の誤り : " + std::string( e.description() ) ); }

	StageFile f;
	Log log{ file_name, f.warnings };
	Row row( root, log );
	if ( row.whole( "format", FORMAT_VERSION, FORMAT_VERSION ); ! row.is_valid() ) { COMMON_THROW_EXCEPTION_MESSAGE( file_name + ": 読めない形式の版です（format = " + std::to_string( FORMAT_VERSION ) + " だけ読めます）" ); }
	read_all( row, f );
	row.finish();
	return f;
}

StageFile load_stage_file( const std::string& file_name )
{
	std::ifstream in( file_name, std::ios::binary );
	if ( ! in.good() ) { COMMON_THROW_EXCEPTION_MESSAGE( "ステージのファイル \"" + file_name + "\" を開けません" ); }
	std::stringstream ss;
	ss << in.rdbuf();
	return parse_stage_file( ss.str(), file_name );
}

} // namespace blue_sky::chase_stage
