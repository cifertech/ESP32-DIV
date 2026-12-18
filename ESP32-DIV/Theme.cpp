#include "shared.h"
#include "SettingsStore.h"


/* Field order is UiPalette (shared.h): bg, fg, icon, text, accent, line,
 * lable, warn, ok. The accent and warn fields were literals (0x3166 / 0xFBE4),
 * so the first paint used the old amber until applyThemeToPalette() ran --
 * which made the boot screen flash the wrong colour. Both now come from the
 * palette constants. */
UiPalette UI = { BG_Dark, FG_Dark, ICON_Dark, TEXT_Dark, ACCENT_NAVY_DEFAULT,
                 LINE_Dark, L_Dark, ICON_Dark, GREEN };

uint16_t uiUniversalColor() {
  return UI.warn;
}

void applyThemeToPalette(Theme t) {
  const uint16_t universal = accentColor565(settings().accentColor);

  if (t == Theme::Light) {
    UI.bg     =  BG_Light;
    UI.fg     =  FG_Light;
    UI.icon   =  universal;
    UI.text   =  TEXT_Light;
    UI.line   =  LINE_Light;
    UI.accent =  UI_ACCENT;
    UI.lable  =  L_Light;
    UI.warn   =  universal;
    UI.ok     =  GREEN;

  } else {
    UI.bg     =  BG_Dark;
    UI.fg     =  FG_Dark;
    UI.icon   =  universal;
    UI.text   =  TEXT_Dark;
    UI.line   =  LINE_Dark;
    UI.accent =  UI_ACCENT;
    UI.lable  =  L_Dark;
    UI.warn   =  universal;
    UI.ok     =  GREEN;
  }
}
