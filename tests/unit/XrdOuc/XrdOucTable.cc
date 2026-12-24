#include "XrdOuc/XrdOucTable.hh"

#include <gtest/gtest.h>

#include <string>

namespace {

int Count(int *, void *arg) {
  ++*static_cast<int *>(arg);
  return 0;
}

// Fill the slots 0 to n-1 with items which have their slot number as the key
void Fill(XrdOucTable<int> &table, int n) {
  for (int i = 0; i < n; i++)
    ASSERT_EQ(table.Insert(new int(i), std::to_string(i).c_str()), i);
}

} // namespace

// The other items must stay visible when the item in the highest slot goes,
// in a full table and in a table with free slots.
TEST(XrdOucTableTest, RemoveOfHighestSlotKeepsOtherItems) {
  for (int size : {6, 12}) {
    XrdOucTable<int> table(size);
    Fill(table, 6);

    for (int last = 5; last >= 0; last--) {
      table.Delete(last);

      int count = 0;
      table.Apply(Count, &count);
      EXPECT_EQ(count, last) << "table size " << size;

      for (int i = 0; i < last; i++) {
        EXPECT_NE(table.Find(std::to_string(i).c_str()), nullptr) << i;
        EXPECT_NE(table.Item(i), nullptr) << i;
      }
      EXPECT_EQ(table.Item(last), nullptr);
    }
  }
}

TEST(XrdOucTableTest, RemoveOfHighestSlotSkipsFreeSlots) {
  XrdOucTable<int> table(6);
  Fill(table, 6);

  table.Delete(3);
  table.Delete(4);
  table.Delete(5);

  int next = 0;
  EXPECT_EQ(table.Next(next), 0);
  EXPECT_EQ(table.Next(next), 1);
  EXPECT_EQ(table.Next(next), 2);
  EXPECT_EQ(table.Next(next), -1);
}

// No slot may get lost, whatever the order of the removals
TEST(XrdOucTableTest, AllSlotsAreReusable) {
  XrdOucTable<int> table(4);

  for (int round = 0; round < 3; round++) {
    for (int i = 0; i < 4; i++)
      ASSERT_GE(table.Insert(new int(i), std::to_string(i).c_str()), 0);
    EXPECT_EQ(table.Alloc(), -1);

    for (const char *key : {"3", "2", "0", "1"})
      table.Delete(key);
    EXPECT_EQ(table.Find("1"), nullptr);
  }
}
