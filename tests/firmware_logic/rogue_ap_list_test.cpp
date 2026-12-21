#include "RogueApList.h"
#include <cassert>
#include <cstring>
int main() {
  rogue_ap::Allowlist list;
  const uint8_t a[6]={0,1,2,3,4,5}, b[6]={6,7,8,9,10,11};
  assert(!list.contains(a));
  assert(list.toggle(a) && list.count==1 && list.contains(a));
  assert(list.toggle(b) && list.count==2 && list.contains(b));
  assert(list.toggle(a) && list.count==1 && !list.contains(a) && list.contains(b));
  uint8_t bytes[12]; std::memcpy(bytes,b,6); std::memcpy(bytes+6,a,6);
  rogue_ap::Allowlist restored;
  assert(restored.load(bytes,sizeof(bytes)) && restored.count==2);
  assert(restored.contains(a) && restored.contains(b));
  uint8_t duplicate[12]; std::memcpy(duplicate,a,6); std::memcpy(duplicate+6,a,6);
  assert(!restored.load(duplicate,sizeof(duplicate)) && restored.count==0);
  assert(!restored.load(bytes,7));
  uint8_t full[rogue_ap::kCapacity*6];
  for (int i=0;i<rogue_ap::kCapacity;i++) { std::memset(full+i*6,0,6); full[i*6+5]=i; }
  assert(restored.load(full,sizeof(full)) && restored.count==rogue_ap::kCapacity);
  uint8_t extra[6]={9,9,9,9,9,99};
  assert(!restored.toggle(extra) && restored.count==rogue_ap::kCapacity);
}
