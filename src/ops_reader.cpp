#include "pageforge/ops_reader.h"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pageforge {

namespace {

bool IsBlankOrComment(const std::string& line) {
  for (char c : line) {
    if (std::isspace(static_cast<unsigned char>(c))) continue;
    return c == '#';
  }
  return true;
}

Key ParseKey(const std::string& tok) {
  std::size_t i = (tok.size() > 1 && (tok[0] == '-' || tok[0] == '+')) ? 1 : 0;
  if (i == tok.size()) throw std::runtime_error("bad key '" + tok + "'");
  for (; i < tok.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(tok[i]))) {
      throw std::runtime_error("bad key '" + tok + "'");
    }
  }
  try {
    return static_cast<Key>(std::stoll(tok));
  } catch (const std::exception&) {
    throw std::runtime_error("bad key '" + tok + "'");
  }
}

}  // namespace

bool ParseOpLine(const std::string& line, IndexOp* out) {
  if (IsBlankOrComment(line)) return false;

  std::istringstream in(line);
  std::string op;
  in >> op;

  std::size_t want_keys = 1;
  if (op == "I") {
    out->type = OpType::kInsert;
  } else if (op == "G") {
    out->type = OpType::kGet;
  } else if (op == "D") {
    out->type = OpType::kDelete;
  } else if (op == "S") {
    out->type = OpType::kRangeScan;
    want_keys = 2;
  } else {
    throw std::runtime_error("unknown operation '" + op + "' (expected I, G, D or S)");
  }

  std::string a, b, extra;
  if (!(in >> a)) throw std::runtime_error("missing key in: " + line);
  out->key = ParseKey(a);
  out->hi = 0;
  if (want_keys == 2) {
    if (!(in >> b)) throw std::runtime_error("range scan needs <lo> <hi>: " + line);
    out->hi = ParseKey(b);
  }
  if (in >> extra) throw std::runtime_error("unexpected text in: " + line);
  return true;
}

std::vector<IndexOp> ReadOps(std::istream& in) {
  std::vector<IndexOp> ops;
  std::string line;
  std::size_t line_no = 0;
  while (std::getline(in, line)) {
    ++line_no;
    IndexOp op;
    try {
      if (ParseOpLine(line, &op)) ops.push_back(op);
    } catch (const std::runtime_error& e) {
      throw std::runtime_error("line " + std::to_string(line_no) + ": " + e.what());
    }
  }
  return ops;
}

std::vector<IndexOp> ReadOpsFile(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open operations file: " + path);
  try {
    return ReadOps(in);
  } catch (const std::runtime_error& e) {
    throw std::runtime_error(path + ": " + e.what());
  }
}

}  // namespace pageforge
