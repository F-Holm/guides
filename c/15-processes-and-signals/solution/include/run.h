#ifndef RUN_H
#define RUN_H

#include "parse.h"

/* Runs every command of the pipeline, waits for all of them, and returns a
 * shell-style status: the exit code of the last command, or 128 + signal. */
int pipeline_run(const struct pipeline *p);

#endif /* RUN_H */
