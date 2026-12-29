#include "BoxVisibility.h"

#include <cmath>

namespace blue_sky::graphics
{

bool is_box_visible( const ModelBox& box, const Matrix& world_view, float_t scale_x, float_t scale_y, float_t margin )
{
	const Vector c = Vector( box.center.x(), box.center.y(), box.center.z(), 1.f ) * world_view;
	const Vector axes[] = {
		Vector( box.half.x(), 0.f, 0.f, 0.f ) * world_view,
		Vector( 0.f, box.half.y(), 0.f, 0.f ) * world_view,
		Vector( 0.f, 0.f, box.half.z(), 0.f ) * world_view,
	};

	// 面 : x·ax + y·ay + z·az <= 0 の側が内
	auto is_outside = [&] ( float_t ax, float_t ay, float_t az )
	{
		float_t reach = 0.f;
		for ( const auto& a : axes ) { reach += std::abs( a.x() * ax + a.y() * ay + a.z() * az ); }
		return c.x() * ax + c.y() * ay + c.z() * az > reach;
	};

	return ! is_outside( 0.f, 0.f, -1.f )
		&& ! is_outside( scale_x, 0.f, - margin ) && ! is_outside( - scale_x, 0.f, - margin )
		&& ! is_outside( 0.f, scale_y, - margin ) && ! is_outside( 0.f, - scale_y, - margin );
}

} // namespace blue_sky::graphics
