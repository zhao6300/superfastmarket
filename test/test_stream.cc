#include <gtest/gtest.h>
#include "config.h"  // Real configuration class for testing
#include "stream.h"

using namespace sdk;

// StreamTest Fixture
class StreamTest : public ::testing::Test {
 protected:
  Config* config;

  void SetUp() override {
    std::string yaml_path = "../etc/market_api.yaml";
    config = config_create(yaml_path.c_str());
  }

  void TearDown() override { 
    config_destroy(config);
  }
};

// Test StreamMarker functionality
TEST_F(StreamTest, StreamMarkerInitialization) {
  StreamMarker marker;
  EXPECT_EQ(marker.first(), 0);
  EXPECT_EQ(marker.last(), 0);
  EXPECT_EQ(marker.commit_size(), 0);
  EXPECT_EQ(marker.size(), 0);
  EXPECT_EQ(marker.delay_size(), 0);
  EXPECT_FALSE(marker.ready_size());
}

TEST_F(StreamTest, StreamMarkerIncrementAndCommit) {
  StreamMarker marker;
  marker.inc_last(5);
  EXPECT_EQ(marker.last(), 5);
  marker.commit(3);
  EXPECT_EQ(marker.commit_size(), 3);
  EXPECT_EQ(marker.delay_size(), 2);
  marker.inc_first(2);
  EXPECT_EQ(marker.first(), 2);
  EXPECT_EQ(marker.size(), 3);
}

// Test FPGAStream functionality
TEST_F(StreamTest, FPGAStreamInitialization) {
  FPGAStream stream(config);
  EXPECT_NO_THROW(stream.open());
  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, FPGAStreamReceiveDataAndMarker) {
  FPGAStream stream(config);
  stream.open();

  msg_t* msg = stream.next();
  EXPECT_NE(msg, nullptr);  // Ensure the message is not null after receiving data
  stream.close();
}

TEST_F(StreamTest, FPGAStreamInitializationFailure) {
  FPGAStream stream(config);
  EXPECT_THROW(stream.open(), std::runtime_error);  // Simulating an error in initialization
}

// Test NICStream functionality
TEST_F(StreamTest, NICStreamInitialization) {
  NICStream stream(config);
  EXPECT_NO_THROW(stream.open());
  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, NICStreamReserveAndDrop) {
  NICStream stream(config);
  stream.open();

  msg_t* msg = stream.reserve(1);
  ASSERT_NE(msg, nullptr);
  EXPECT_EQ(stream.size(), 1);

  stream.drop(1);
  EXPECT_EQ(stream.size(), 0);

  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, NICStreamNextWithNoData) {
  NICStream stream(config);
  stream.open();
  EXPECT_EQ(stream.next(), nullptr);  // No data should be available initially
  stream.close();
}

TEST_F(StreamTest, NICStreamCommitSize) {
  NICStream stream(config);
  stream.open();

  stream.reserve(3);
  stream.commit(2);

  EXPECT_EQ(stream.size(), 3);
  EXPECT_EQ(stream.first(), 0);
  EXPECT_EQ(stream.last(), 3);

  EXPECT_NO_THROW(stream.close());
}

// Test EFStream functionality
TEST_F(StreamTest, EFStreamInitialization) {
  EFStream stream(config);
  EXPECT_NO_THROW(stream.open());
  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, EFStreamPollingAndSizeUpdate) {
  EFStream stream(config);
  stream.open();

  stream.poll();                // Simulate polling
  EXPECT_EQ(stream.size(), 0);  // Ensure the marker size remains 0 initially

  stream.drop(1);               // Drop a message
  EXPECT_EQ(stream.size(), 0);  // Ensure size is updated accordingly

  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, EFStreamNextAndPutMsg) {
  EFStream stream(config);
  stream.open();

  msg_t* msg = stream.next();
  ASSERT_NE(msg, nullptr);      // Ensure we get a message from the device
  EXPECT_EQ(stream.size(), 1);  // Size should be updated after polling

  stream.put_msg(msg);          // Put the message back into the device
  EXPECT_EQ(stream.size(), 0);  // Size should be updated accordingly

  EXPECT_NO_THROW(stream.close());
}

TEST_F(StreamTest, EFStreamDropMessages) {
  EFStream stream(config);
  stream.open();

  stream.drop(3);               // Drop 3 messages
  EXPECT_EQ(stream.size(), 0);  // Ensure the size is zero after dropping

  EXPECT_NO_THROW(stream.close());
}

// Main entry point for tests
int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
