#pragma once

// miniz without its zlib-compatible names: they are static functions in the
// header, which warn as unused in every file that includes it, and they
// would clash with zlib's. Include this, never <miniz.h> directly.
#ifndef MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#endif
#include <miniz.h>
