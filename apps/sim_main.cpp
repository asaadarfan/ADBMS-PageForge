// ./sim <trace_file> <frames> <policy>
// Prints exactly one line:
// <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>

#include <cctype>
#include <exception>
#include <iostream>
#include <string>

#include "pageforge/buffer_pool.h"
#include "pageforge/policy_factory.h"
#include "pageforge/trace_reader.h"

namespace {

void PrintUsage(const char* prog) {
  std::cerr << "usage: " << prog << " <trace_file> <frames> <policy>\n"
            << "  policy = lru | clock | lru2 | arc\n";
}

bool ParseFrames(const std::string& s, std::size_t* out) {
  if (s.empty()) return false;
  for (char c : s) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  try {
    *out = static_cast<std::size_t>(std::stoull(s));
  } catch (const std::exception&) {
    return false;
  }
  return *out > 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 4) {
    PrintUsage(argv[0]);
    return 1;
  }
  const std::string trace_path = argv[1];
  const std::string policy_name = argv[3];

  std::size_t frames = 0;
  if (!ParseFrames(argv[2], &frames)) {
    std::cerr << "error: frames must be a positive integer, got '" << argv[2]
              << "'\n";
    return 1;
  }

  auto policy = pageforge::MakePolicy(policy_name, frames);
  if (!policy) {
    std::cerr << "error: unknown or unimplemented policy '" << policy_name
              << "'\n";
    PrintUsage(argv[0]);
    return 1;
  }

  try {
    const auto accesses = pageforge::ReadTraceFile(trace_path);
    pageforge::BufferPool pool(frames, std::move(policy));
    for (const auto& a : accesses) {
      pool.Access(a);
    }
    std::cout << pool.ResultLine() << '\n';
  } catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
