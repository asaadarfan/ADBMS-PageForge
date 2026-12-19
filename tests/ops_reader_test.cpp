#include <sstream>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

#include "pageforge/ops_reader.h"

using pageforge::IndexOp;
using pageforge::OpType;
using pageforge::ParseOpLine;

TEST(OpsReader, ParsesEveryOperation) {
  IndexOp op;
  ASSERT_TRUE(ParseOpLine("I 54485", &op));
  EXPECT_EQ(op.type, OpType::kInsert);
  EXPECT_EQ(op.key, 54485);

  ASSERT_TRUE(ParseOpLine("G 12", &op));
  EXPECT_EQ(op.type, OpType::kGet);
  EXPECT_EQ(op.key, 12);

  ASSERT_TRUE(ParseOpLine("D 8\r", &op));
  EXPECT_EQ(op.type, OpType::kDelete);
  EXPECT_EQ(op.key, 8);

  ASSERT_TRUE(ParseOpLine("S 5 12", &op));
  EXPECT_EQ(op.type, OpType::kRangeScan);
  EXPECT_EQ(op.key, 5);
  EXPECT_EQ(op.hi, 12);

  ASSERT_TRUE(ParseOpLine("I -7", &op));
  EXPECT_EQ(op.key, -7);
}

TEST(OpsReader, SkipsCommentsAndBlankLines) {
  IndexOp op;
  EXPECT_FALSE(ParseOpLine("# comment", &op));
  EXPECT_FALSE(ParseOpLine("", &op));
  EXPECT_FALSE(ParseOpLine("  ", &op));
}

TEST(OpsReader, RejectsMalformedLines) {
  IndexOp op;
  EXPECT_THROW(ParseOpLine("X 1", &op), std::runtime_error);
  EXPECT_THROW(ParseOpLine("I", &op), std::runtime_error);
  EXPECT_THROW(ParseOpLine("I abc", &op), std::runtime_error);
  EXPECT_THROW(ParseOpLine("S 1", &op), std::runtime_error);
  EXPECT_THROW(ParseOpLine("G 1 2", &op), std::runtime_error);
}

TEST(OpsReader, ReadsTinyHashFile) {
  auto ops = pageforge::ReadOpsFile(std::string(PAGEFORGE_TRACES_DIR) +
                                    "/idx_tiny_hash.ops");
  ASSERT_EQ(ops.size(), 11u);
  EXPECT_EQ(ops[0].type, OpType::kInsert);
  EXPECT_EQ(ops[0].key, 4);
  EXPECT_EQ(ops[10].type, OpType::kGet);
  EXPECT_EQ(ops[10].key, 8);
}

TEST(OpsReader, ErrorNamesTheLine) {
  std::istringstream in("I 1\nI 2\nQ 3\n");
  try {
    pageforge::ReadOps(in);
    FAIL() << "expected an exception";
  } catch (const std::runtime_error& e) {
    EXPECT_NE(std::string(e.what()).find("line 3"), std::string::npos);
  }
}
