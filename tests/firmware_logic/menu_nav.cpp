#include "MenuNav.h"
#include <cassert>
int main() {
  assert(wrapMenuIndex(0, -1, 7) == 6);
  assert(wrapMenuIndex(6, 1, 7) == 0);
  assert(wrapMenuIndex(0, -1, 6) == 5);
  assert(wrapMenuIndex(5, 1, 6) == 0);
  assert(wrapMenuIndex(25, 1, 6) == 2);
  assert(wrapMenuIndex(-4, -1, 6) == 1);
  assert(wrapMenuIndex(3, 1, 0) == 0);
  assert(wrapMenuIndex(3, -1, -2) == 0);
}
