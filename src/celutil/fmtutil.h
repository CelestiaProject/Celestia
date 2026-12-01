#pragma once

#include <fmt/format.h>

namespace celestia::util
{

template<typename ParseContext>
void fmtParseError([[maybe_unused]] ParseContext& ctx, const char* message)
{
#if FMT_VERSION >= 110000
    fmt::report_error(message);
#elif FMT_VERSION >= 100000
    fmt::throw_format_error(message);
#else
    ctx.on_error(message);
#endif
}

} // end namespace celestia::util
