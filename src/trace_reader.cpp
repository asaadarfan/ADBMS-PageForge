#include "pageforge/trace_reader.h"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pageforge {

namespace {

bool IsBlankOrComment(const std::string& line) {
  for (char c : line) {
    if (std::isspace(static_cast<unsigned char>(c))) {
      continue;
    }
    return c == '#';
  }
  return true;  // only whitespace
}

}  // namespace

bool ParseTraceLine(const std::string& line, PageAccess* out) {
  if (IsBlankOrComment(line)) {
    return false;
  }

  std::istringstream in(line);
  std::string page_tok;
  std::string type_tok;
  std::string extra;
  if (!(in >> page_tok >> type_tok) || (in >> extra)) {
    throw std::runtime_error("expected '<page_id> <R|W>', got: " + line);
  }

  // Page IDs are non-negative integers; reject signs and trailing junk.
  for (char c : page_tok) {
    if (!std::isdigit(static_cast<unsigned char>(c))) {
      throw std::runtime_error("bad page id '" + page_tok + "'");
    }
  }
  PageId page = 0;
  try {
    page = static_cast<PageId>(std::stoull(page_tok));
  } catch (const std::exception&) {
    throw std::runtime_error("bad page id '" + page_tok + "'");
  }

  AccessType type;
  if (type_tok == "R" || type_tok == "r") {
    type = AccessType::kRead;
  } else if (type_tok == "W" || type_tok == "w") {
    type = AccessType::kWrite;
  } else {
    throw std::runtime_error("bad access type '" + type_tok +
                             "' (expected R or W)");
  }

  out->page = page;
  out->type = type;
  return true;
}

std::vector<PageAccess> ReadTrace(std::istream& in) {
  std::vector<PageAccess> accesses;
  std::string line;
  std::size_t line_no = 0;
  while (std::getline(in, line)) {
    ++line_no;
    PageAccess a;
    try {
      if (ParseTraceLine(line, &a)) {
        accesses.push_back(a);
      }
    } catch (const std::runtime_error& e) {
      throw std::runtime_error("line " + std::to_string(line_no) + ": " +
                               e.what());
    }
  }
  return accesses;
}

std::vector<PageAccess> ReadTraceFile(const std::string& path) {
  std::ifstream in(path);
  if (!in) {
    throw std::runtime_error("cannot open trace file: " + path);
  }
  try {
    return ReadTrace(in);
  } catch (const std::runtime_error& e) {
    throw std::runtime_error(path + ": " + e.what());
  }
}

}  // namespace pageforge
