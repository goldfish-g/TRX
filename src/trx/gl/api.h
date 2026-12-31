#pragma once

// OpenGL as the platform offers it. The renderer includes this header rather
// than an OpenGL loader, so that each platform can bring its own. The
// TRX_GL_HAS_* flags say what the platform can do. The renderer asks them
// before it uses such a feature.
#include <trx/gl/api_generic.h>
