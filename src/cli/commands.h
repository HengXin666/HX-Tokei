// hx-tokei subcommands; each returns the process exit code
#pragma once

#include "context.h"

namespace tokei::cli {

int cmdSummary(const Context &c);    // today, week, range
int cmdTop(const Context &c);
int cmdSites(const Context &c);
int cmdNow(const Context &c);
int cmdExport(const Context &c);
int cmdReclassify(const Context &c);
int cmdDoctor(const Context &c);
int cmdNativeHost(int argc, char **argv);
void printUsage();

} // namespace tokei::cli
