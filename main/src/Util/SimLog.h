#ifndef CODEE_SIMLOG_H
#define CODEE_SIMLOG_H

/**
 * Tiny tracing helper for the QEMU simulation build. Compiles to nothing on
 * hardware, so it is safe to sprinkle into screen/game constructors.
 */
#ifdef CODEE_SIM
#include <cstdio>
#define SIM_LOG(fmt, ...) std::printf("[SIM] " fmt "\n", ##__VA_ARGS__)
#else
#define SIM_LOG(fmt, ...) ((void) 0)
#endif

#endif // CODEE_SIMLOG_H
