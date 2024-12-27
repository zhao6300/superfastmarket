#include <gtest/gtest.h>

#include <thread>

#include "config.h"
#include "gate.h"
#include "memory.h"
#include "stream.h"
#include "types.h"

using namespace sdk;

class MockStream : public StreamBase {
 public:
  MockStream(Config* config) : StreamBase(config, "MockStream") {}
  ~MockStream() override = default;

  int open() override { return 0; }
  int close() override { return 0; }
  msg_t* next() override {
    static msg_t msg;
    return &msg;
  }
  void put_msg(msg_t* msg) override {}
};

class GateTest : public ::testing::Test {
 protected:
  Gate gate;
  Config config;
  MockStream mock_stream{&config};

  void SetUp() override { gate.set_stream(&mock_stream); }
};

TEST_F(GateTest, InitialState) {
  EXPECT_EQ(gate.status(), GateStatus::kClosed);
  EXPECT_EQ(gate.commit_num(), 0u);
}

TEST_F(GateTest, OpenGate) {
  gate.open();
  EXPECT_EQ(gate.status(), GateStatus::kOpen);
}

TEST_F(GateTest, CloseGate) {
  gate.open();
  gate.close();
  EXPECT_EQ(gate.status(), GateStatus::kClosing);
}

TEST_F(GateTest, SwitchStream) {
  MockStream new_stream(&config);
  gate.switch_stream(&new_stream);
  EXPECT_EQ(gate.status(), GateStatus::kOpen);
}

TEST_F(GateTest, FastPathBehavior) {
  gate.set_fast_path(true);
  EXPECT_EQ(gate.pressure(10), 0);

  gate.set_fast_path(false);
  EXPECT_EQ(gate.pressure(10), 10);
}

TEST_F(GateTest, WaitForOpen) {
  std::thread thread([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    gate.open();
  });

  gate.wait_for_open();
  EXPECT_EQ(gate.status(), GateStatus::kOpen);
  thread.join();
}

TEST_F(GateTest, GetNextMessage) {
  gate.open();
  msg_t* msg = gate.next();
  EXPECT_NE(msg, nullptr);
}

TEST_F(GateTest, PutMessage) {
  msg_t msg;
  gate.put_msg(&msg);
  EXPECT_EQ(gate.commit_num(), 1u);
}

TEST_F(GateTest, BusyWaitForOpen) {
  std::thread thread([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    gate.open();
  });

  gate.busy_wait_for_open();
  EXPECT_EQ(gate.status(), GateStatus::kOpen);
  thread.join();
}

TEST_F(GateTest, NullStream) {
  gate.set_stream(nullptr);
  EXPECT_EQ(gate.next(), nullptr);
}

TEST_F(GateTest, NotifyOnSwitchStream) {
  MockStream new_stream(&config);
  std::thread thread([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    gate.switch_stream(&new_stream, true);
  });

  gate.wait_for_open();
  EXPECT_EQ(gate.status(), GateStatus::kOpen);
  thread.join();
}

TEST_F(GateTest, MultiThreadedOpenAndClose) {
  std::thread open_thread([&]() {
    for (int i = 0; i < 10; ++i) {
      gate.open();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  });

  std::thread close_thread([&]() {
    for (int i = 0; i < 10; ++i) {
      gate.close();
      std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
  });

  open_thread.join();
  close_thread.join();

  EXPECT_NE(gate.status(), GateStatus::kSwitching);
}

TEST_F(GateTest, MultiThreadedSwitchStream) {
  MockStream new_stream(&config);

  std::thread switch_thread([&]() {
    for (int i = 0; i < 5; ++i) {
      gate.switch_stream(&new_stream, true);
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  });

  std::thread wait_thread([&]() {
    for (int i = 0; i < 5; ++i) {
      gate.wait_for_open();
      std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
  });

  switch_thread.join();
  wait_thread.join();

  EXPECT_EQ(gate.status(), GateStatus::kOpen);
}

TEST_F(GateTest, MultiThreadedSwitchStream2) {
  MockStream new_stream1(&config);
  MockStream new_stream2(&config);

  std::atomic<int> switch_count = {0};

  std::thread switch_thread([&]() {
    for (int i = 0; i < 5; ++i) {
      if (i % 2 == 0) {
        gate.switch_stream(&new_stream1, true);
      } else {
        gate.switch_stream(&new_stream2, true);
      }
      ++switch_count;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  });

  std::thread wait_thread([&]() {
    for (int i = 0; i < 5; ++i) {
      gate.wait_for_open();
      GateStatus current_status = gate.status();
      EXPECT_EQ(current_status, GateStatus::kOpen);
      std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
  });

  switch_thread.join();
  wait_thread.join();

  EXPECT_EQ(switch_count.load(), 5);
  EXPECT_EQ(gate.status(), GateStatus::kOpen);

  // Check if the last stream set is correct
  Stream* current_stream =
      (switch_count % 2 == 0) ? &new_stream1 : &new_stream2;
  EXPECT_EQ(gate.next(), current_stream->next());
}
