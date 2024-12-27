#include "gtest/gtest.h"
#include <thread>
#include <vector>
#include "queue.h"

constexpr size_t QUEUE_SIZE = 8;
constexpr int NIL = -1;

class AtomicQueueTest : public ::testing::Test {
protected:
    AtomicQueue<int, QUEUE_SIZE, NIL> queue;
};

TEST_F(AtomicQueueTest, QueueIsEmptyInitially) {
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0);
    EXPECT_FALSE(queue.full());
}

TEST_F(AtomicQueueTest, PushAndPopSingleElement) {
    EXPECT_TRUE(queue.push(10));
    EXPECT_FALSE(queue.empty());
    EXPECT_EQ(queue.size(), 1);

    int value = queue.pop();
    EXPECT_EQ(value, 10);
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0);
}

TEST_F(AtomicQueueTest, PushUntilFull) {
    for (size_t i = 0; i < QUEUE_SIZE; ++i) {
        EXPECT_TRUE(queue.push(static_cast<int>(i)));
    }
    EXPECT_TRUE(queue.full());
    EXPECT_EQ(queue.size(), QUEUE_SIZE);

    // Pushing beyond capacity
    EXPECT_FALSE(queue.push(100));
}

TEST_F(AtomicQueueTest, PopFromEmptyQueueReturnsNil) {
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.pop(), NIL);
}

TEST_F(AtomicQueueTest, PushAndPopMultipleElements) {
    const std::vector<int> values = {1, 2, 3, 4};
    for (int value : values) {
        EXPECT_TRUE(queue.push(value));
    }

    for (size_t i = 0; i < values.size(); ++i) {
        EXPECT_EQ(queue.pop(), values[i]);
    }

    EXPECT_TRUE(queue.empty());
}

TEST_F(AtomicQueueTest, IteratorFunctionality) {
    for (int i = 0; i < static_cast<int>(QUEUE_SIZE / 2); ++i) {
        queue.push(i);
    }

    auto it = queue.begin();
    auto end = queue.end();
    int expected_value = 0;

    while (it != end) {
        EXPECT_EQ(*it, expected_value++);
        ++it;
    }

    EXPECT_EQ(expected_value, QUEUE_SIZE / 2);
}

TEST_F(AtomicQueueTest, ConstIteratorFunctionality) {
    for (int i = 0; i < static_cast<int>(QUEUE_SIZE / 2); ++i) {
        queue.push(i);
    }

    const auto& const_queue = queue;
    auto it = const_queue.cbegin();
    auto end = const_queue.cend();
    int expected_value = 0;

    while (it != end) {
        EXPECT_EQ(*it, expected_value++);
        ++it;
    }

    EXPECT_EQ(expected_value, QUEUE_SIZE / 2);
}

TEST_F(AtomicQueueTest, PushPopStressTest) {
    for (int i = 0; i < 100; ++i) {
        EXPECT_TRUE(queue.push(i));
        EXPECT_EQ(queue.pop(), i);
    }

    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0);
}

TEST_F(AtomicQueueTest, MultiThreadedPushAndPop) {
    constexpr int NUM_THREADS = 4;
    constexpr int ITEMS_PER_THREAD = 100;
    std::vector<std::thread> threads;

    // Push elements concurrently
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < ITEMS_PER_THREAD; ++i) {
                queue.push(i);
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    threads.clear();

    // Pop elements concurrently
    std::vector<int> results;
    std::mutex results_mutex;
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < ITEMS_PER_THREAD; ++i) {
                int value = queue.pop();
                std::lock_guard<std::mutex> lock(results_mutex);
                results.push_back(value);
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    // Verify results
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(results.size(), NUM_THREADS * ITEMS_PER_THREAD);
}
