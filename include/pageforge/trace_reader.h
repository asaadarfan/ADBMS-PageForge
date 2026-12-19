#pragma once

#include <istream>
#include <string>
#include <vector>

#include "pageforge/types.h"

namespace pageforge {

// Parses one trace line "<page_id> <R|W>".
// Returns false for lines to skip: blank lines and comments starting with '#'.
// Throws std::runtime_error for a malformed line.
bool ParseTraceLine(const std::string& line, PageAccess* out);

// Reads every access from a stream, in order. Errors name the line number.
std::vector<PageAccess> ReadTrace(std::istream& in);

// Reads a trace file. Throws std::runtime_error if it cannot be opened.
std::vector<PageAccess> ReadTraceFile(const std::string& path);

}  // namespace pageforge
