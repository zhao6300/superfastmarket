#include <gtest/gtest.h>

#include "fpga_device.h"
#include "utils.h"

namespace details {
namespace fpga {

class FPGADeviceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    // Setup code if needed
  }

  void TearDown() override {
    // Cleanup code if needed
  }
};

TEST_F(FPGADeviceTest, GenerateRegisterActionsTest) {
  std::string symbol = "HO2501-C-2350";
  int32_t index = 1;
  auto construct_id = stringToHex(symbol);

  auto actions = generate_register_actions(construct_id, index);

  ASSERT_EQ(actions.size(), 14);

  EXPECT_EQ(actions[0].address, 0x1010);
  EXPECT_EQ(actions[0].value, hexstr_to_int32("2350"));
  EXPECT_EQ(actions[0].description, "Write ConstructId[31:0]");

  EXPECT_EQ(actions[1].address, 0x1011);
  EXPECT_EQ(actions[1].value, hexstr_to_int32("C-23"));
  EXPECT_EQ(actions[1].description, "Write ConstructId[63:32]");

  EXPECT_EQ(actions[2].address, 0x1012);
  EXPECT_EQ(actions[2].value, hexstr_to_int32("HO25"));
  EXPECT_EQ(actions[2].description, "Write ConstructId[95:64]");

  EXPECT_EQ(actions[3].address, 0x1013);
  EXPECT_EQ(actions[3].value, hexstr_to_int32(""));
  EXPECT_EQ(actions[3].description, "Write ConstructId[127:96]");

  EXPECT_EQ(actions[4].address, 0x1014);
  EXPECT_EQ(actions[4].value, index);
  EXPECT_EQ(actions[4].description, "Write Index");

  EXPECT_EQ(actions[5].address, 0x100f);
  EXPECT_EQ(actions[5].value, 0x11);
  EXPECT_EQ(actions[5].description, "Write 0x100f 0x11");

  EXPECT_EQ(actions[6].address, 0x000f);
  EXPECT_EQ(actions[6].expected_value, 0x0003);
  EXPECT_EQ(actions[6].description, "Read 0x000f, expected 0x0003");

  EXPECT_EQ(actions[7].address, 0x100f);
  EXPECT_EQ(actions[7].value, 0x101);
  EXPECT_EQ(actions[7].description, "Write 0x100f 0x101");

  EXPECT_EQ(actions[8].address, 0x0010);
  EXPECT_EQ(actions[8].expected_value, hexstr_to_int32("2350"));
  EXPECT_EQ(actions[8].description, "Read ConstructId[31:0]");

  EXPECT_EQ(actions[9].address, 0x0011);
  EXPECT_EQ(actions[9].expected_value, hexstr_to_int32("C-23"));
  EXPECT_EQ(actions[9].description, "Read ConstructId[63:32]");

  EXPECT_EQ(actions[10].address, 0x0012);
  EXPECT_EQ(actions[10].expected_value, hexstr_to_int32("HO25"));
  EXPECT_EQ(actions[10].description, "Read ConstructId[95:64]");

  EXPECT_EQ(actions[11].address, 0x0013);
  EXPECT_EQ(actions[11].expected_value, hexstr_to_int32(""));
  EXPECT_EQ(actions[11].description, "Read ConstructId[127:96]");

  EXPECT_EQ(actions[12].address, 0x0014);
  EXPECT_EQ(actions[12].expected_value, 0x1);
  EXPECT_EQ(actions[12].description,
            "Read State and Index, expected state=0x1, Index=0");

  EXPECT_EQ(actions[13].address, 0x100f);
  EXPECT_EQ(actions[13].value, 0x0);
  EXPECT_EQ(actions[13].description, "Write 0x100f 0x0 (have config done)");
}

TEST_F(FPGADeviceTest, GenerateRegisterActionsDifferentIndex) {
  std::string construct_id = "HO2501-C-2350";
  int32_t index = 2;

  auto actions = generate_register_actions(construct_id, index);

  ASSERT_EQ(actions.size(), 14);

  EXPECT_EQ(actions[4].address, 0x1014);
  EXPECT_EQ(actions[4].value, index);
  EXPECT_EQ(actions[4].description, "Write Index");
}

TEST_F(FPGADeviceTest, GenerateRegisterActionsDifferentConstructID) {
  std::string construct_id = "AB1234-X-5678";
  int32_t index = 1;

  auto actions = generate_register_actions(construct_id, index);

  ASSERT_EQ(actions.size(), 14);

  EXPECT_EQ(actions[0].address, 0x1010);
  EXPECT_EQ(actions[0].value, hexstr_to_int32("5678"));
  EXPECT_EQ(actions[0].description, "Write ConstructId[31:0]");

  EXPECT_EQ(actions[1].address, 0x1011);
  EXPECT_EQ(actions[1].value, hexstr_to_int32("X-12"));
  EXPECT_EQ(actions[1].description, "Write ConstructId[63:32]");

  EXPECT_EQ(actions[2].address, 0x1012);
  EXPECT_EQ(actions[2].value, hexstr_to_int32("AB12"));
  EXPECT_EQ(actions[2].description, "Write ConstructId[95:64]");

  EXPECT_EQ(actions[3].address, 0x1013);
  EXPECT_EQ(actions[3].value, hexstr_to_int32(""));
  EXPECT_EQ(actions[3].description, "Write ConstructId[127:96]");
}

}  // namespace fpga
}  // namespace details

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}