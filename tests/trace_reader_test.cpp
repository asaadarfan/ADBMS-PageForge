#include <sstream>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

#include "pageforge/trace_reader.h"

using pageforge::AccessType;
using pageforge::PageAccess;
using pageforge::ParseTraceLine;
using pageforge::ReadTrace;
using pageforge::ReadTraceFile;

TEST(TraceReader, ParsesReadAndWrite) {
  PageAccess a;
  ASSERT_TRUE(ParseTraceLine("17 R", &a));
  EXPECT_EQ(a.page, 17u);
  EXPECT_EQ(a.type, AccessType::kRead);

  ASSERT_TRUE(ParseTraceLine("3 W", &a));
  EXPECT_EQ(a.page, 3u);
  EXPECT_EQ(a.type, AccessType::kWrite);
}

TEST(TraceReader, SkipsCommentsAndBlankLines) {
  PageAccess a;
  EXPECT_FALSE(ParseTraceLine("# a comment", &a));
  EXPECT_FALSE(ParseTraceLine("   # indented comment", &a));
  EXPECT_FALSE(ParseTraceLine("", &a));
  EXPECT_FALSE(ParseTraceLine("   \t", &a));
  EXPECT_FALSE(ParseTraceLine("\r", &a));
}

TEST(TraceReader, AcceptsWindowsLineEndings) {
  PageAccess a;
  ASSERT_TRUE(ParseTraceLine("42 W\r", &a));
  EXPECT_EQ(a.page, 42u);
  EXPECT_EQ(a.type, AccessType::kWrite);
}

TEST(TraceReader, RejectsMalformedLines) {
  PageAccess a;
  EXPECT_THROW(ParseTraceLine("12", &a), std::runtime_error);
  EXPECT_THROW(ParseTraceLine("12 X", &a), std::runtime_error);
  EXPECT_THROW(ParseTraceLine("abc R", &a), std::runtime_error);
  EXPECT_THROW(ParseTraceLine("-1 R", &a), std::runtime_error);
  EXPECT_THROW(ParseTraceLine("1 R extra", &a), std::runtime_error);
}

TEST(TraceReader, ReadsStreamInOrderAndReportsLineNumber) {
  std::istringstream in("# header\n1 R\n\n2 W\n3 R\n");
  auto trace = ReadTrace(in);
  ASSERT_EQ(trace.size(), 3u);
  EXPECT_EQ(trace[0].page, 1u);
  EXPECT_EQ(trace[1].page, 2u);
  EXPECT_EQ(trace[1].type, AccessType::kWrite);
  EXPECT_EQ(trace[2].page, 3u);

  std::istringstream bad("1 R\n2 Q\n");
  try {
    ReadTrace(bad);
    FAIL() << "expected an exception";
  } catch (const std::runtime_error& e) {
    EXPECT_NE(std::string(e.what()).find("line 2"), std::string::npos);
  }
}

TEST(TraceReader, ReadsTinyTraceFile) {
  auto trace = ReadTraceFile(std::string(PAGEFORGE_TRACES_DIR) + "/tiny.trace");
  ASSERT_EQ(trace.size(), 24u);
  int writes = 0;
  for (const auto& a : trace) {
    if (a.type == AccessType::kWrite) ++writes;
  }
  EXPECT_EQ(writes, 4);
  EXPECT_EQ(trace.front().page, 1u);
  EXPECT_EQ(trace.back().page, 1u);
}

TEST(TraceReader, MissingFileThrows) {
  EXPECT_THROW(ReadTraceFile("no/such/file.trace"), std::runtime_error);
}
