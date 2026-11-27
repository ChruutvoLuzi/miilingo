/* Miilingo: language lessons for the Nintendo 3DS. */
#include <3ds.h>
#include <stdlib.h>

#include "content.h"
#include "gfx.h"
#include "lang.h"
#include "lesson.h"
#include "save.h"
#include "scene.h"
#include "screens.h"
#include "speech.h"

/* First start: follow the console's language where the app speaks it. */
static void pick_first_language(void)
{
    u8 lang = CFG_LANGUAGE_EN;

    if (R_SUCCEEDED(cfguInit())) {
        CFGU_GetSystemLanguage(&lang);
        cfguExit();
    }
    g_save.app = lang == CFG_LANGUAGE_DE ? 1 : 0;
}

static Screen update(Screen scr)
{
    switch (scr) {
    case SCR_TITLE:
        return title_update();
    case SCR_HOME:
        return home_update();
    case SCR_SETTINGS:
        return settings_update();
    case SCR_UNITS:
        return units_update();
    case SCR_LESSON:
        switch (lesson_update()) {
        case LESSON_DONE: return SCR_RESULT;
        case LESSON_QUIT: return SCR_UNITS;
        default: return SCR_LESSON;
        }
    case SCR_RESULT:
        return result_update();
    default:
        return scr;
    }
}

static void draw_top(Screen scr)
{
    switch (scr) {
    case SCR_TITLE: title_draw_top(); break;
    case SCR_HOME: home_draw_top(); break;
    case SCR_SETTINGS: settings_draw_top(); break;
    case SCR_UNITS: units_draw_top(); break;
    case SCR_LESSON: lesson_draw_top(); break;
    case SCR_RESULT: result_draw_top(); break;
    default: break;
    }
}

static void draw_bottom(Screen scr)
{
    switch (scr) {
    case SCR_TITLE: title_draw_bottom(); break;
    case SCR_HOME: home_draw_bottom(); break;
    case SCR_SETTINGS: settings_draw_bottom(); break;
    case SCR_UNITS: units_draw_bottom(); break;
    case SCR_LESSON: lesson_draw_bottom(); break;
    case SCR_RESULT: result_draw_bottom(); break;
    default: break;
    }
}

int main(void)
{
    Screen scr = SCR_TITLE;

    romfsInit();
    gfx_init();
    lang_init();
    content_init();
    scene_init();
    speech_init();
    srand((unsigned)svcGetSystemTick());
    if (!save_load())
        pick_first_language();

    while (aptMainLoop()) {
        Screen next;

        gfx_read_input();
        scene_poll();
        next = update(scr);
        if (next == SCR_EXIT)
            break;
        if (next != scr)
            ui_entered();
        scr = next;

        gfx_frame_begin();
        for (int eye = 0; eye < 2; eye++) {
            if (!gfx_top_begin(eye, COL_NAVY))
                break;
            draw_top(scr);
        }
        gfx_bottom_begin(COL_WOOD);
        scene_desktop();
        draw_bottom(scr);
        gfx_frame_end();
    }

    speech_exit();
    scene_exit();
    gfx_exit();
    romfsExit();
    return 0;
}
