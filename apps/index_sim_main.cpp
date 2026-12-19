// ./index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
//
// Prints two lines: the structure line of the index, then the buffer pool
// line. With --dump, every page access is printed first as "<page_id> <R|W>".

#include <cctype>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "pageforge/buffer_pool.h"
#include "pageforge/index_runner.h"
#include "pageforge/ops_reader.h"
#include "pageforge/page_tracker.h"
#include "pageforge/policy_factory.h"

namespace {

void PrintUsage(const char* prog) {
  std::cerr << "usage: " << prog
            << " <ops_file> <hash|btree> <frames> <policy> [--dump]\n"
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
  bool dump = false;
  std::vector<std::string> args;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--dump") {
      dump = true;
    } else {
      args.push_back(a);
    }
  }
  if (args.size() != 4) {
    PrintUsage(argv[0]);
    return 1;
  }
  const std::string& ops_path = args[0];
  const std::string& index_name = args[1];
  const std::string& policy_name = args[3];

  std::size_t frames = 0;
  if (!ParseFrames(args[2], &frames)) {
    std::cerr << "error: frames must be a positive integer, got '" << args[2]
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
    const auto ops = pageforge::ReadOpsFile(ops_path);
    pageforge::BufferPool pool(frames, std::move(policy));
    pageforge::PageTracker tracker(&pool, dump ? &std::cout : nullptr);

    auto index = pageforge::MakeIndex(index_name, tracker);
    if (!index) {
      std::cerr << "error: unknown or unimplemented index '" << index_name
                << "' (expected hash or btree)\n";
      PrintUsage(argv[0]);
      return 1;
    }

    pageforge::RunOps(ops, *index);
    std::cout << index->StructureLine() << '\n' << pool.ResultLine() << '\n';
  } catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
