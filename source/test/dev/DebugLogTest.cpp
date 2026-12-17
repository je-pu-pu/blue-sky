#include "pch.h"

#include <blue_sky/DebugLog.h>

#include <ostream>

namespace
{

/// 書き出しにいつも失敗する出力先（コンソールを開いていないときの std::cout の代わり）
class FailingStreamBuf : public std::streambuf
{
protected:
	int overflow( int ) override { return traits_type::eof(); }
	int sync() override { return -1; }
};

} // namespace

/// 元の出力先が失敗しても、std::endl の後の行が続けて書ける（以前は最初の std::endl で止まり、以降がログに残らなかった）
TEST( DebugLogTest, KeepsWritingWhenOriginalFails )
{
	FailingStreamBuf original;
	blue_sky::DebugLogStreamBuf buffer( & original );
	std::ostream out( & buffer );

	out << std::endl;
	EXPECT_TRUE( out.good() );

	out << std::endl;
	EXPECT_TRUE( out.good() );
}
