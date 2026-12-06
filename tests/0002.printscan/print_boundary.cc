// Buffered print must never write past the end of the output buffer.
//
// This is the reduced repro for the buffered output overrun: a line shaped as
// literal + integer + longer literal puts a reserve-printable argument next to
// scatter-printable ones, and when the line straddles the end of the buffer the
// print path accepts it as fitting, writes past `obuffer_end`, and from then on
// a scatter write computes `end - curr` on a cursor that is already past the
// end.  That turns into a ~2^64 free-space count and dies inside memcpy.
//
// Expected failure before the fix, on an otherwise idle machine:
//   abort/Access violation after exactly one buffer of output, i.e. after
//   262144 bytes for the default 128 KiB buffer, with the faulting stack
//     VCRUNTIME140!memcpy
//       fast_io::freestanding::non_overlapped_copy_n
//         fast_io::details::scatter_write_all_impl
//           fast_io::operations::decay::scatter_write_all_decay<
//             basic_io_buffer_ref<basic_io_buffer<basic_file_wrapper<
//               basic_nt_family_file<18,char8_t>, ...>, ...>>>>
// A pass is: the program exits 0 and the output file contains
// `iterations` complete lines.
//
// Two argument shapes are covered on purpose.  The literal form is the reduced
// case; the string_view form exercises the same accounting through the
// scatter/dynamic branch.  The short control line has no scatter argument and
// must never fail.
#include <fast_io.h>
#include <fast_io_device.h>
#include <fast_io_dsal/string_view.h>

namespace
{

constexpr unsigned iterations{400000u};

inline void print_literal_line(::fast_io::u8obuf_file &out, unsigned i) throws
{
	::fast_io::io::println(out, u8"t=", i, u8" val=0123456789abcdef0123456789abcdef");
}

inline void print_view_line(::fast_io::u8obuf_file &out, unsigned i,
							::fast_io::containers::basic_string_view<char8_t> value) throws
{
	::fast_io::io::println(out, u8"t=", i, u8" val=", value);
}

} // namespace

int main()
{
	using namespace ::fast_io::io;
	::fast_io::u8obuf_file out{u8"print_boundary.txt", ::fast_io::open_mode::out};

	::fast_io::containers::basic_string_view<char8_t> const value{
		u8"0123456789abcdef0123456789abcdef"};

	for (unsigned i{}; i != iterations; ++i)
	{
		// Short line: no scatter argument, always fits on its own.
		println(out, u8"t=", i);

		// The failing shapes.
		print_literal_line(out, i);
		print_view_line(out, i, value);
	}
	return 0;
}
