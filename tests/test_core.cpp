#include <cassert>
#include <iostream>
#include "../src/utils.h"

int main() {
  using namespace tvda;

  // Case-insensitive drive comparison
  assert(IsSameDriveLetter(L"X:\\TV\\a.mkv", L"x:\\TV Shows\\b.mkv") == true);
  assert(IsSameDriveLetter(L"X:\\TV\\a.mkv", L"A:\\TV\\b.mkv") == false);

  // Manual action logic
  assert(ManualActionToString(RecommendManualAction(false, false)) == L"CONSIDER_QBT_RELOCATE_FOR_HARDLINK");
  assert(ManualActionToString(RecommendManualAction(true, true)) == L"PREFER_KEEP_LINKED_COPY");
  assert(ManualActionToString(RecommendManualAction(true, false)) == L"MANUAL_DELETE_CANDIDATE");

  std::wcout << L"All tests passed.\n";
  return 0;
}
