#pragma once

#include <blue_sky/type.h>

#include <sol/sol.hpp>

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

namespace blue_sky::lab
{

/**
 * 表現の実験室の、表現 1 つ（media/lab/<名前>/main.lua）
 *
 *     title  = "一覧に出す名前"
 *     params = {
 *         split = { "分割数", 1, 32, 8 },					-- スライダー
 *         lines = { "線を重ねる", true },					-- チェックボックス
 *         model = { "モデル", { "goal", "robot" }, "robot" },	-- 一覧から選ぶ（初めの値を省くと、先頭）
 *         clear = { "全部消す" },								-- 押しボタン（押した次の 1 フレームだけ true）
 *     }
 *     function setup() … end			-- 選んだとき・書き直したとき
 *     function update( dt ) … end		-- 毎フレーム。params.split は、スライダーの今の値
 *
 * 表現ごとに別の Lua を持つので、変数はほかの表現とも本編とも混ざらない。書き間違えても落とさず、理由を get_error で返して止まる。
 */
class LabScript
{
public:
	/// 調整する値 1 つ
	struct Parameter
	{
		enum class Kind
		{
			NUMBER,		///< 数
			FLAG,		///< 真偽（value が 0 以外なら真）
			CHOICE,		///< 一覧から選ぶ（value は choices の添字）
			BUTTON,		///< 押しボタン（value が 0 以外なら、押された）
		};

		string_t	name;				///< Lua での名前
		string_t	label;				///< 画面での名前
		Kind		kind = Kind::NUMBER;
		std::vector< string_t >	choices;
		float_t		min = 0.f;
		float_t		max = 1.f;
		float_t		default_value = 0.f;
		float_t		value = 0.f;
	};

	/// 表現から呼べる関数を登録する（main.lua を実行する前に 1 回呼ばれる）
	using Bind = std::function< void( sol::state& ) >;

private:
	std::unique_ptr< sol::state >			lua_;
	sol::table								params_;		///< Lua の params（今の値を入れた表）
	string_t								title_;
	std::vector< Parameter >				parameters_;
	string_t								error_;

	std::chrono::steady_clock::time_point	call_limit_;	///< この時刻を過ぎても終わらなければ、無限の繰り返しとみなして止める

	void run( const string_t& source, const string_t& chunk_name, const Bind& );
	void read_parameters( const string_t& source );
	static bool read_parameter( const sol::table&, Parameter& );
	void write_parameters();

	template< typename ... Args > bool call( const char_t* function_name, Args ... );
	bool check( const sol::protected_function_result& );

	static int on_error( lua_State* );
	static void on_count( lua_State*, lua_Debug* );

public:
	/// source を読んで、調整する値を調べる（setup はまだ呼ばない）。chunk_name は、誤りの場所に出す名前
	LabScript( const string_t& source, const string_t& chunk_name, const Bind& );

	LabScript( const LabScript& ) = delete;
	LabScript& operator = ( const LabScript& ) = delete;

	/// 物を並べる処理を呼ぶ
	void setup();

	/// 毎フレームの処理を呼ぶ。誤りがあれば、その後は呼んでも何もしない
	void update( float_t delta_time );

	const string_t& get_title() const { return title_; }
	std::vector< Parameter >& get_parameters() { return parameters_; }

	/// 書き直す前の値を引き継ぐ（範囲と初期値を書き換えた値は、新しい初期値にする）
	void inherit_values( const std::vector< Parameter >& );

	/// 止まった理由（動いているなら空）
	const string_t& get_error() const { return error_; }

	/// main.lua を実行せずに、title だけを読む（無ければ空）
	static string_t find_title( const string_t& source );
};

} // namespace blue_sky::lab
