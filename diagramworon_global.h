#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(DIAGRAMWORON_LIB)
#  define DIAGRAMWORON_EXPORT Q_DECL_EXPORT
# else
#  define DIAGRAMWORON_EXPORT Q_DECL_IMPORT
# endif
#else
# define DIAGRAMWORON_EXPORT
#endif
