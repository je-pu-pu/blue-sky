#include "App.h"
#include <blue_sky/DebugLog.h>
#include "GameMain.h"
#include "GameSettings.h"
#include "resource.h"

#include <win/Tablet.h>
#include <win/Rect.h>
#include <win/Point.h>
#include <win/LastError.h>

#include <common/string.h>

#include <winnls32.h>
#include <imm.h>

#pragma comment( lib, "imm32.lib" )

#include <wtsapi32.h>

#pragma comment( lib, "wtsapi32.lib" )

#include <boost/filesystem.hpp>
#include <iostream>

// デバッグ用のコンソール（std::cout の出力先）。リリースビルドでは開かない
#ifdef _DEBUG
#define ENABLE_DEBUG_CONSOLE
#endif

//□コンストラクタ
App::App()
	: hInst( nullptr )
	, hWnd( nullptr )
	, hMutex( nullptr )
	, class_name_( "blue-sky" )
	, title_( "blue-sky" )
	, style_( get_window_style() )
	, width_( DEFAULT_WIDTH )
	, height_( DEFAULT_HEIGHT )
	, is_active_( false )
	, is_mouse_in_window_( false )
	, is_clip_cursor_enabled_( false )
	, config_( new Config() )
	, user_config_( new Config() )
{
	/*
	TCHAR exe_path[ MAX_PATH ];
	GetModuleFileName( 0, exe_path, MAX_PATH );

	boost::filesystem::path dir_path = exe_path;
	boost::filesystem::current_path( dir_path.parent_path() );
	*/

	// C ランタイムの文字の扱いも UTF-8 にする（中の文字列は UTF-8。以前は "" で、日本語の Windows では Shift-JIS になっていた）
	setlocale( LC_CTYPE, ".UTF8" );

	// 開発用 : BLUE_SKY_BACKGROUND を設定すると裏で動かす（窓を前面に出さず、フォーカスを取らず、カーソルを隠さず・閉じ込めない）。
	// 自動の確かめでゲームを何度も起動しても、使っている人のほかの作業を邪魔しないため
	is_background_ = GetEnvironmentVariableA( "BLUE_SKY_BACKGROUND", nullptr, 0 ) > 0;

#ifdef ENABLE_DEBUG_CONSOLE
	// コンソールを開けなくてもゲームは続ける（出力が見えないだけ）
	// 裏で動かすときは開かない（新しいコンソールの窓が前面に出てしまい、閉じる操作もそちらに届いて強制終了になるため。出力は log/blue-sky.log にある）
	if ( ! is_background_ && AllocConsole() )
	{
		FILE* out = nullptr;
		freopen_s( & out, "CONOUT$", "w", stdout );

		// 出す文字は UTF-8（/utf-8 でコンパイルしている）。新しく作ったコンソールはシステムの既定（日本語の Windows では Shift-JIS の 932）で
		// 表示するので、UTF-8 として表示させる（以前は日本語が化けていた）
		SetConsoleOutputCP( CP_UTF8 );
	}
#endif
}

//□デストラクタ
App::~App()
{
	ReleaseMutex( hMutex );			// ミューテックス開放
	WINNLSEnableIME( hWnd, TRUE );	// IME表示

	clip_cursor( false );

#ifdef ENABLE_DEBUG_CONSOLE
	FreeConsole();
#endif
}

//■初期化
bool App::Init(HINSTANCE hi, int nCmdShow)
{
	// 設定を読み込む : 開発用・エンジンの設定と、ユーザーの設定（無ければ前者から引き継ぐ）
	config_->set_log_handler( & blue_sky::debug_log );
	user_config_->set_log_handler( & blue_sky::debug_log );
	config_->load_file( "blue-sky.config" );
	blue_sky::game_settings::load_user_settings_file( * user_config_, * config_ );

	// 表示設定は、ゲーム中のストアと同じ登録（既定値・範囲）で読む
	// （以前は App とストアがばらばらに読み、既定値が 800x600 と 1920x1080 の 2 つあり、範囲の検査も違った）
	bool initial_full_screen = false;
	blue_sky::game_settings::read_initial_display( * user_config_, width_, height_, initial_full_screen );

	//インスタンスハンドルをコピー
	hInst = hi;
	//２重起動防止
	// 裏で動かす確かめは別の名前にして、遊んでいる窓と同時に動かせるようにする
	const string_t mutex_name = title_ + ( is_background_ ? " (background)" : "" );
	hMutex = OpenMutex( MUTEX_ALL_ACCESS, FALSE, mutex_name.c_str() );
	
	if ( hMutex )
	{
		CloseHandle(hMutex);
		return false;
	}

	hMutex = CreateMutex( nullptr, FALSE, mutex_name.c_str() );

	//WNDCLASS構造体
	WNDCLASS wc = {
		CS_HREDRAW | CS_VREDRAW,				//スタイル
		WinProc,								//プロシージャ関数
		0,										//拡張用パラメータ
		0,										//拡張用パラメータ
		hInst,									//インスタンスハンドル
		LoadIcon( hi, MAKEINTRESOURCE( IDI_ICON1 ) ),			//アイコン
		LoadCursor( nullptr, IDC_ARROW ),		//マウスカーソル
		(HBRUSH)GetStockObject(BLACK_BRUSH),	//背景色
		nullptr,								//メニュー
		class_name_.c_str(),					//クラス名
	};
	//ウィンドウクラスの登録
	if(! RegisterClass(&wc))	return false;

	// ウィンドウサイズの取得
	RECT rc = { 0, 0, width_, height_ };
	AdjustWindowRect( & rc, style_, FALSE );
	int w = rc.right - rc.left;
	int h = rc.bottom - rc.top;
	int x = is_background_ ? get_offscreen_x() : ( GetSystemMetrics( SM_CXSCREEN ) - w ) / 2;
	int y = ( GetSystemMetrics( SM_CYSCREEN ) - h ) / 2;

	//ウインドウ作成
	hWnd = CreateWindowEx(
		is_background_ ? WS_EX_NOACTIVATE : 0,		// 裏で動かすときは、クリックされても前面に出ず・フォーカスを取らない
		class_name_.c_str(),	//クラス名
		title_.c_str(),		//タイトル
		is_background_ ? style_ & ~WS_VISIBLE : style_,		// 裏で動かすときは、作った瞬間にフォーカスを取らないよう、隠したまま作る（後で SW_SHOWNOACTIVATE で出す）
		x,					//表示座標
		y,					//
		w,					//サイズ
		h,					//
		nullptr,			//親ウィンドウのハンドル
		nullptr,			//メニューのハンドル
		hInst,				//インスタンスハンドル
		this				//ウィンドウ作成データ アドレス（WM_NCCREATE で受け取り、ウィンドウに結び付ける）
	);

	if ( ! hWnd )
	{
		return false;
	}
	
	if ( initial_full_screen )
	{
		set_full_screen( true );
	}

	// 入力の出来事を Raw Input（WM_INPUT）で受け取る。登録できなければ以前のやり方（ポーリング・WM_KEYDOWN・DirectInput）を使う
	// プロセスの文字コード（blue-sky-exe.utf8.manifest で UTF-8 にしている。Windows 10 1903 より前では効かず、システムの既定になる）
	blue_sky::debug_log( "[文字コード] プロセスの文字コード : " + std::to_string( GetACP() ) + ( GetACP() == CP_UTF8 ? "（UTF-8）" : "（UTF-8 ではない。日本語などを含むパス・タイトルが化けることがある）" ) );

	is_raw_input_enabled_ = blue_sky::raw_input::register_devices( hWnd );
	blue_sky::debug_log( is_raw_input_enabled_ ? "[Input] Raw Input を登録しました（キーボード・マウス）" : "[Input] Raw Input を登録できませんでした。以前のやり方（ポーリング・WM_KEYDOWN・DirectInput）で読みます" );

	// ゲームを初期化する
	game_main_ = std::make_unique< blue_sky::GameMain >( * this );
	game_ = game_main_.get();
	game_main_->setup_scene();
	
	ShowWindow( hWnd, is_background_ ? SW_SHOWNOACTIVATE : nCmdShow );		//表示

	if ( is_background_ )
	{
		blue_sky::debug_log( "[開発用] 裏で動かします（BLUE_SKY_BACKGROUND）: 画面の外に置き、カーソルを隠さず・閉じ込めず、入力を受け取りません" );
	}

	UpdateWindow( hWnd );				//描画

	// ロックの解除を受け取る（WM_WTSSESSION_CHANGE）。ロック中に起動したときなどに、窓を置き直す
	if ( ! WTSRegisterSessionNotification( hWnd, NOTIFY_FOR_THIS_SESSION ) )
	{
		blue_sky::debug_log( "[App] ロックの解除の知らせを登録できませんでした" );
	}

	log_window_placement( "起動" );

	// WINNLSEnableIME(hWnd, FALSE);	//IME非表示

	return true;
}

//□メッセージループ
int App::MessageLoop()
{
	MSG msg;

	while ( true )
	{
		if ( PeekMessage( & msg, nullptr, 0, 0, PM_REMOVE ) )
		{
			if ( msg.message == WM_QUIT)
			{
				break;
			}

			TranslateMessage( & msg );
			DispatchMessage( & msg );

			// ウィンドウプロシージャの中で起きた例外は、ここで投げ直す（WinMain が受け止める）
			if ( pending_exception_ )
			{
				std::exception_ptr e = pending_exception_;
				pending_exception_ = nullptr;
				std::rethrow_exception( e );
			}
		}
		else
		{
			if ( ! game_->update() )
			{
				// 次のフレームまで眠る（メッセージが来たらすぐ起きる）
				// 以前は Sleep( 0 ) で回り続け、CPU のコアを 1 つ使い切っていた
				const DWORD wait = game_->get_idle_wait_msec();

				if ( wait > 0 )
				{
					MsgWaitForMultipleObjects( 0, nullptr, FALSE, wait, QS_ALLINPUT );
				}
			}
		}
	}

	// 正常に終わったときだけ、設定などを保存して後片付けする（例外で抜けたときは、壊れた状態を保存しない）
	if ( game_ )
	{
		game_->shutdown();
	}

	return static_cast< int >( msg.wParam );
}

/**
 * ウィンドウプロシージャ
 *
 * 例外を user32 の外へ出さない（x64 ではコールバックをまたぐ例外が握りつぶされることがある）。
 * 中で起きた例外は預けておき、メッセージループに戻ってから投げ直す。
 */
LRESULT CALLBACK App::WinProc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
	// ウィンドウに結び付けた App（CreateWindowEx の最後の引数で渡し、WM_NCCREATE で覚える）。以前は App のシングルトンを使っていた
	if ( msg == WM_NCCREATE )
	{
		const auto* create = reinterpret_cast< const CREATESTRUCT* >( lp );
		SetWindowLongPtr( hwnd, GWLP_USERDATA, reinterpret_cast< LONG_PTR >( create->lpCreateParams ) );
	}

	App* app = reinterpret_cast< App* >( GetWindowLongPtr( hwnd, GWLP_USERDATA ) );

	if ( ! app )
	{
		return DefWindowProc( hwnd, msg, wp, lp );
	}

	try
	{
		return app->WinProcImpl( hwnd, msg, wp, lp );
	}
	catch ( ... )
	{
		app->pending_exception_ = std::current_exception();
		return 0;
	}
}

LRESULT App::WinProcImpl( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
	extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

	if ( ImGui_ImplWin32_WndProcHandler( hwnd, msg, wp, lp ) )
	{
		return true;
	}

	switch ( msg )
	{
	case WM_CREATE:
	{
		SetCursor( nullptr );
		break;
	}
	case WM_SIZE:
	{
		// int w = ( lp >>  0 ) & 0xFFFF;
		// int h = ( lp >> 16 ) & 0xFFFF;

		on_resize( hwnd );
		break;
	}
	case WM_MOVE:
	case WM_EXITSIZEMOVE:
	{
		// 窓が動いたら閉じ込める範囲も動かす。
		// また、Windows は窓の移動の処理（タイトルバーをつかむ。クリックして窓を選ぶだけでも通る）を終えるときに閉じ込めを外すので、掛け直す
		// （外れたままだと、見えないカーソルが窓の外へ出て、クリックでほかの窓に切り替わる）
		this->clip_cursor( is_clip_cursor_enabled_ );
		break;
	}
	case WM_INPUT:
	{
		on_raw_input( lp );
		return DefWindowProc( hwnd, msg, wp, lp );		// WM_INPUT は DefWindowProc で後始末する
	}
	case WM_KEYDOWN:
	{
		on_key_down( wp, lp );
		break;
	}
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	{
		// 短いクリックを取りこぼさない（ボタンの状態は毎フレームのポーリングで読んでいるため）。Raw Input が使えるならそちらで記録する
		if ( this->game_ && ! this->is_raw_input_enabled_ )
		{
			this->game_->on_raw_key_down( msg == WM_LBUTTONDOWN ? VK_LBUTTON : msg == WM_RBUTTONDOWN ? VK_RBUTTON : VK_MBUTTON );
		}

		return DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_SYSKEYDOWN:
	{
		return on_system_key_down( wp, lp ) ? 0 : DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_SYSCOMMAND:
	{
		// Alt や F10 を単独で押したときに、ウィンドウメニューのモードに入ってゲームの入力が奪われないようにする
		if ( ( wp & 0xFFF0 ) == SC_KEYMENU )
		{
			return 0;
		}

		return DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_IME_COMPOSITION:
	{
		on_ime_composition( hwnd, lp );
		return DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_IME_ENDCOMPOSITION:
	{
		if ( this->game_ )
		{
			this->game_->on_ime_composition( std::u32string() );
		}

		return DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_CHAR:
	{
		if ( this->game_ )
		{
			this->game_->on_key_down( static_cast< char_t >( wp ) );
		}

		break;
	}
	case WM_MOUSEMOVE:
	{
		if ( ! this->is_mouse_in_window_ )
		{
			this->is_mouse_in_window_ = true;
			this->show_cursor( this->game_->is_show_cursor() );

			TRACKMOUSEEVENT track_mouse_event = { sizeof( TRACKMOUSEEVENT ), TME_LEAVE, hwnd };
			TrackMouseEvent( & track_mouse_event );
		}

		break;
	}
	case WM_MOUSELEAVE:
	{
		this->is_mouse_in_window_ = false;
		this->show_cursor( this->game_->is_show_cursor() );

		break;
	}
	case WM_MOUSEWHEEL:
	{
		if ( this->game_ )
		{
			this->game_->on_mouse_wheel( GET_WHEEL_DELTA_WPARAM( wp ) );
		}

		break;
	}
	case WM_ACTIVATEAPP:
	{
		this->set_active( LOWORD( wp ) != 0 );

		// フォーカスを失うと離したことを受け取れないので、押している状態を忘れる
		this->raw_input_decoder_.reset();

		if ( wp )
		{
			// フォーカスを失って解除された排他フルスクリーンを、設定に合わせて戻す
			if ( this->game_ )
			{
				this->game_->on_activated();
			}
		}

		break;
	}
	case WM_WTSSESSION_CHANGE:
	{
		if ( wp == WTS_SESSION_LOCK )
		{
			blue_sky::debug_log( "[App] 画面がロックされました" );
		}
		else if ( wp == WTS_SESSION_UNLOCK )
		{
			refit_window( "ロックの解除" );
		}

		break;
	}
	case WM_WINDOWPOSCHANGING:
	{
		// 裏で動かすときは、どこから動かされても（全画面・解像度の変更・ロックの解除など）、画面の外の一番後ろに置く。
		// 画面の中に置くと、読み込みの間の黒い窓が、使っている人の画面（遊んでいるゲームなど）を覆う
		if ( is_background_ )
		{
			auto* position = reinterpret_cast< WINDOWPOS* >( lp );
			position->x = get_offscreen_x();
			position->hwndInsertAfter = HWND_BOTTOM;
			position->flags = ( position->flags & ~( SWP_NOMOVE | SWP_NOZORDER ) ) | SWP_NOACTIVATE;
		}

		return DefWindowProc( hwnd, msg, wp, lp );
	}
	case WM_DISPLAYCHANGE:
	{
		refit_window( "画面の構成の変化" );
		break;
	}
	case WM_DESTROY:
	{
		WTSUnRegisterSessionNotification( hwnd );
		PostQuitMessage( 0 );
		break;
	}
	case WM_ACTIVATE:
	{
		if ( win::Tablet::is_enabled() )
		{
			get_tablet()->on_activate( wp, lp );
		}
		break;
	}
	case WT_PACKET:
	{
		if ( win::Tablet::is_enabled() )
		{
			get_tablet()->on_packet( wp, lp );
		}
		break;
	}
	default:
		return DefWindowProc( hwnd, msg, wp, lp );
	}

	return	0;
}

void App::on_raw_input( LPARAM lp )
{
	// 入力の出来事（キー・マウスボタンの押す/離す・相対の移動量）。フレームの間に起きたことを順に渡す
	std::vector< blue_sky::raw_input::Event > events;

	if ( game_ && blue_sky::raw_input::read( lp, raw_input_decoder_, events ) )
	{
		blue_sky::raw_input::dispatch( events, * game_, & blue_sky::debug_log );
	}
}

void App::on_key_down( WPARAM wp, LPARAM lp )
{
	// 押し続けによるキーリピートは、ファンクションキー（ミュート・フルスクリーンなどの切り替え）には渡さない
	const bool is_repeat = ( lp & ( 1 << 30 ) ) != 0;
	const bool is_function_key = wp >= VK_F1 && wp <= VK_F24;

	// 押下の記録は Raw Input が使えるならそちらで行う（二重に記録しない）
	if ( game_ && ! is_repeat && ! is_raw_input_enabled_ )
	{
		game_->on_raw_key_down( static_cast< int >( wp ) );
	}

	if ( game_ && ! ( is_repeat && is_function_key ) )
	{
		game_->on_special_key_down( static_cast< int >( wp ) );
	}
}

bool App::on_system_key_down( WPARAM wp, LPARAM lp )
{
	if ( game_ && ! ( lp & ( 1 << 30 ) ) && ! is_raw_input_enabled_ )
	{
		game_->on_raw_key_down( static_cast< int >( wp ) );
	}

	// Alt+Enter : フルスクリーンの切り替え（DXGI の自動処理は止めてある）
	if ( wp == VK_RETURN && ( lp & ( 1 << 29 ) ) && ! ( lp & ( 1 << 30 ) ) )
	{
		if ( game_ )
		{
			game_->on_toggle_full_screen();
		}

		return true;
	}

	return false;
}

void App::on_ime_composition( HWND hwnd, LPARAM lp )
{
	// 変換中の文字を UI に見せる（確定した文字は DefWindowProc が WM_CHAR にして届ける）
	if ( ( lp & GCS_COMPSTR ) && game_ )
	{
		std::u32string composition;

		if ( HIMC imc = ImmGetContext( hwnd ) )
		{
			const LONG bytes = ImmGetCompositionStringW( imc, GCS_COMPSTR, nullptr, 0 );

			if ( bytes > 0 )
			{
				std::wstring w( static_cast< size_t >( bytes ) / sizeof( wchar_t ), L'\0' );
				ImmGetCompositionStringW( imc, GCS_COMPSTR, w.data(), bytes );

				// UTF-16 → UTF-32（サロゲートペアを組み立てる）
				for ( size_t i = 0; i < w.size(); i++ )
				{
					const char32_t c = w[ i ];

					if ( c >= 0xD800 && c <= 0xDBFF && i + 1 < w.size() )
					{
						composition.push_back( 0x10000 + ( ( c - 0xD800 ) << 10 ) + ( static_cast< char32_t >( w[ i + 1 ] ) - 0xDC00 ) );
						i++;
					}
					else
					{
						composition.push_back( c );
					}
				}
			}

			ImmReleaseContext( hwnd, imc );
		}

		game_->on_ime_composition( composition );
	}
}

win::Tablet* App::get_tablet()
{
	if ( ! tablet_ )
	{
		tablet_ = std::make_unique< win::Tablet >( hWnd );
	}

	return tablet_.get();
}

void App::set_active( bool active )
{
	if ( active != is_active_ )
	{
		blue_sky::debug_log( active ? "[App] 窓がアクティブになりました（入力を受け取ります）" : "[App] 窓がアクティブでなくなりました（入力を受け取りません）" );
	}

	is_active_ = active;

	// 閉じ込めはアクティブなときだけ効かせ、ほかの窓に切り替えたら外す
	// （以前は外さず、ほかのアプリで作業していてもカーソルがゲームの窓に閉じ込められることがあった）
	this->clip_cursor( is_clip_cursor_enabled_ );
}

void App::on_resize( HWND /* hwnd */ )
{
	if ( ! this->hWnd )
	{
		return;
	}

	// 窓の大きさが変わったら、閉じ込める範囲も合わせる
	this->clip_cursor( is_clip_cursor_enabled_ );

	if ( this->game_ )
	{
		this->game_->on_resize();
	}
}

int App::get_offscreen_x()
{
	return GetSystemMetrics( SM_XVIRTUALSCREEN ) + GetSystemMetrics( SM_CXVIRTUALSCREEN ) + 100;
}

void App::refit_window( const char_t* reason )
{
	if ( ! hWnd )
	{
		return;
	}

	log_window_placement( reason );

	if ( IsIconic( hWnd ) )
	{
		ShowWindow( hWnd, is_background_ ? SW_SHOWNOACTIVATE : SW_RESTORE );
	}

	if ( is_full_screen_ )
	{
		// 今いるモニター全体に広げ直す（モニターの大きさが変わっていても合う）
		MONITORINFO monitor = { sizeof( MONITORINFO ) };
		GetMonitorInfo( MonitorFromWindow( hWnd, MONITOR_DEFAULTTONEAREST ), & monitor );
		const RECT& r = monitor.rcMonitor;

		SetWindowPos( hWnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW );
	}
	else
	{
		// 窓の真ん中がどのモニターにも入っていなければ、いちばん近いモニターの作業領域の中央へ戻す
		RECT window;
		GetWindowRect( hWnd, & window );
		const POINT center = { ( window.left + window.right ) / 2, ( window.top + window.bottom ) / 2 };

		if ( ! MonitorFromPoint( center, MONITOR_DEFAULTTONULL ) )
		{
			set_size( width_, height_ );
		}
	}

	// 描画の大きさを、窓の今の大きさに合わせ直す（スワップチェーン）
	on_resize( hWnd );

	log_window_placement( "置き直した後" );
}

void App::log_window_placement( const char_t* reason ) const
{
	if ( ! hWnd )
	{
		return;
	}

	RECT window = { }, client = { };
	GetWindowRect( hWnd, & window );
	GetClientRect( hWnd, & client );

	MONITORINFO monitor = { sizeof( MONITORINFO ) };
	GetMonitorInfo( MonitorFromWindow( hWnd, MONITOR_DEFAULTTONEAREST ), & monitor );

	auto text = [] ( const RECT& r )
	{
		return "(" + std::to_string( r.left ) + ", " + std::to_string( r.top ) + ") " + std::to_string( r.right - r.left ) + "x" + std::to_string( r.bottom - r.top );
	};

	blue_sky::debug_log(
		string_t( "[App] 窓の場所（" ) + reason + "）: 窓 " + text( window ) + "・描く所 " + text( client ) + "・モニター " + text( monitor.rcMonitor )
		+ "・最小化 " + ( IsIconic( hWnd ) ? "はい" : "いいえ" ) + "・表示 " + ( IsWindowVisible( hWnd ) ? "はい" : "いいえ" )
		+ "・フルスクリーン " + ( is_full_screen_ ? "はい" : "いいえ" ) + "・画面の数 " + std::to_string( GetSystemMetrics( SM_CMONITORS ) ) );
}

/**
 * カーソルの表示を設定する
 *
 * @param show カーソルを表示する場合は true を、表示しない場合は false を指定する 
 */
void App::show_cursor( bool show )
{
	// 裏で動かすときは、使っている人のカーソルを隠さない
	if ( is_background_ )
	{
		return;
	}

	if ( show != is_show_cursor_enabled_ )
	{
		is_show_cursor_enabled_ = show;

		ShowCursor( show );
		// std::cout << "ShowCursor : " << ShowCursor( show ) << std::endl;
	}
}

void App::clip_cursor( bool clip )
{
	is_clip_cursor_enabled_ = clip;

	// ClipCursor はパソコン全体に効くので、閉じ込めるのはこの窓がアクティブなときだけ（裏で動かすときは閉じ込めない）。
	// 外すのは自分が閉じ込めていたときだけ（ほかのアプリの閉じ込めを壊さない）
	if ( is_clip_cursor_enabled_ && is_active_ && ! is_background_ )
	{
		is_cursor_clipped_ = true;

		const RECT rect = get_client_rect_on_screen();
		ClipCursor( & rect );
	}
	else if ( is_cursor_clipped_ )
	{
		is_cursor_clipped_ = false;
		ClipCursor( nullptr );
	}
}

/// 窓の描く所（クライアント領域）を、画面の座標で返す
RECT App::get_client_rect_on_screen() const
{
	RECT rect;
	GetClientRect( hWnd, & rect );

	POINT point = { rect.left, rect.top };
	ClientToScreen( hWnd, & point );

	rect.left = point.x;
	rect.top = point.y;
	rect.right += point.x;
	rect.bottom += point.y;

	return rect;
}

void App::set_size( int w, int h )
{
	width_ = w;
	height_ = h;

	// フルスクリーンではウィンドウはモニターいっぱいのまま、描画の解像度だけ変える（ウィンドウの大きさが変わらないので WM_SIZE は来ない）
	if ( is_full_screen_ )
	{
		if ( this->game_ )
		{
			this->game_->on_resize();
		}

		return;
	}

	RECT rect = { 0, 0, width_, height_ };
	AdjustWindowRect( & rect, style_, false );

	int ww = rect.right - rect.left;
	int wh = rect.bottom - rect.top;

	// ウィンドウが今あるモニターの作業領域の中央に置く（以前はプライマリモニターの中央へ飛んだ）
	MONITORINFO monitor = { sizeof( MONITORINFO ) };
	GetMonitorInfo( MonitorFromWindow( hWnd, MONITOR_DEFAULTTONEAREST ), & monitor );
	const RECT& work = monitor.rcWork;

	SetWindowPos( hWnd, HWND_NOTOPMOST, work.left + ( ( work.right - work.left ) - ww ) / 2, work.top + ( ( work.bottom - work.top ) - wh ) / 2, ww, wh, get_show_position_flags() );
}

UINT App::get_show_position_flags() const
{
	// 裏で動かすときに SWP_NOACTIVATE を付けないと、起動の直後にほかのアプリからフォーカスを奪う（WM_WINDOWPOSCHANGING で足すのでは遅い）
	return SWP_SHOWWINDOW | SWP_FRAMECHANGED | ( is_background_ ? SWP_NOACTIVATE : 0 );
}

void App::set_full_screen( bool full_screen )
{
	if ( full_screen == is_full_screen_ )
	{
		return;
	}

	is_full_screen_ = full_screen;

	if ( full_screen )
	{
		// 縁なしにして、今いるモニター全体（タスクバーも覆う）に広げる
		MONITORINFO monitor = { sizeof( MONITORINFO ) };
		GetMonitorInfo( MonitorFromWindow( hWnd, MONITOR_DEFAULTTONEAREST ), & monitor );
		const RECT& r = monitor.rcMonitor;

		SetWindowLongPtr( hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE );
		SetWindowPos( hWnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, get_show_position_flags() );
	}
	else
	{
		// ウィンドウの縁を戻し、描画の解像度の大きさにして作業領域の中央に置く
		SetWindowLongPtr( hWnd, GWL_STYLE, style_ );
		set_size( width_, height_ );
	}

	// カーソルの閉じ込めはクライアント領域で決まるので、広さが変わったら決め直す（アクティブでなければ閉じ込めない）
	clip_cursor( is_clip_cursor_enabled_ );

	blue_sky::debug_log( is_full_screen_ ? "[Display] フルスクリーン（ボーダーレス）にしました" : "[Display] ウィンドウに戻しました" );
}

POINT App::client_to_render( POINT point ) const
{
	RECT client;

	if ( ! GetClientRect( hWnd, & client ) || client.right <= 0 || client.bottom <= 0 )
	{
		return point;
	}

	point.x = MulDiv( point.x, width_, client.right );
	point.y = MulDiv( point.y, height_, client.bottom );

	return point;
}

/**
 * タイトルを取得する
 *
 * @return タイトル
 */
const char_t* App::get_title()
{
	if ( hWnd )
	{
		title_.resize( static_cast< string_t::size_type >( GetWindowTextLength( hWnd ) + 1 ) );
		GetWindowText( hWnd, & title_[ 0 ], static_cast< int >( title_.size() ) );
	}

	return title_.c_str();
}

/**
 * タイトルを設定する
 *
 * @param t タイトル
 */
void App::set_title( const char_t* t )
{
	title_ = t;

	if ( hWnd )
	{
		SetWindowText( hWnd, title_.c_str() );
	}
}

/**
 * エラーメッセージを表示する
 *
 * @param message エラーメッセージ
 */
void App::show_error_message( const char_t* message ) const
{
	// 裏で動かすときは、小窓もフォーカスを奪うので出さない（記録だけ）
	if ( is_background_ )
	{
		blue_sky::debug_log( string_t( "[App] エラー : " ) + message );
		return;
	}

	// メッセージは UTF-8（ソースは /utf-8）。ANSI 版の MessageBox では日本語が化けるので UTF-16 にして出す
	MessageBoxW( hWnd, common::convert_to_wstring( message ).c_str(), L"エラー", MB_OK | MB_ICONERROR );
}

DWORD App::get_window_style() const
{
	return WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE;
}

/**
 * ディレクトリが変更された際に実行するハンドラを登録する
 * 
 * @param
 */
void App::watch_directory_change( const char* dir_path, std::function< void () > f )
{
	// 書き込み（LAST_WRITE）に加えて、名前の変更・作成・削除（FILE_NAME）も見張る。
	// 別名のファイルに書いてから本来の名前に置き換えて保存するエディタでは、置き換え（名前の変更）は書き込みの時刻を変えないので
	// LAST_WRITE の通知が来ない。別名に書いたときの通知で読み直した時点で、まだ置き換えが済んでいないと（次のフレームより後なら）、
	// 古い中身のまま終わって変更を取りこぼしていた（MoveFileEx での置き換えで確かめた）。
	// 代わりに、ファイルを作る・消す・名前を変えるたびにも読み直す（1 回の保存で 2 回読み直すことがある。開発ビルドだけなので許す）
	HANDLE h = FindFirstChangeNotification( dir_path, true, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME );

	if ( h == INVALID_HANDLE_VALUE )
	{
		COMMON_THROW_EXCEPTION_MESSAGE( string_t( "App::watch_directory_change() " ) + dir_path + " failed." )
	}

	watch_directory_change_handler_list_[ h ] = f;
}

/**
 * ディレクトリの変更をチェックする
 * 
 */
void App::check_directory_change() const
{
	for ( const auto& i: watch_directory_change_handler_list_ )
	{
		const auto result = WaitForSingleObject( i.first, 0 );

		if ( result == WAIT_FAILED )
		{
			COMMON_THROW_EXCEPTION_MESSAGE( win::LastError().get_error_message() );
		}

		if ( result == WAIT_OBJECT_0 )
		{
			i.second();

			// 監視を継続する
			if ( ! FindNextChangeNotification( i.first ) )
			{
				COMMON_THROW_EXCEPTION_MESSAGE( win::LastError().get_error_message() );
			}
		}
	}
}

void App::close()
{
	PostMessage( hWnd, WM_CLOSE, 0, 0 );
}