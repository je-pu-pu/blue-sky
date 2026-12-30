#pragma once

namespace core::graphics
{

/**
 * 描く先を一時的に替えるときの、元に戻す役
 *
 * GraphicsManager::keep_render_target() が、そのときの描く先・奥行き・範囲を覚えて返す。壊れるときに元へ戻すので、
 * 途中で抜けても戻し忘れない。
 */
class RenderTargetScope
{
public:
	RenderTargetScope() = default;
	RenderTargetScope( const RenderTargetScope& ) = delete;
	RenderTargetScope& operator = ( const RenderTargetScope& ) = delete;
	virtual ~RenderTargetScope() = default;

}; // class RenderTargetScope

} // namespace core::graphics
