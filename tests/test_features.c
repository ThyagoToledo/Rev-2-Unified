/* test_features.c: the parts of the mod switched one by one (native/features_logic.h), on the very file the REModManager package carries (argv[1]). */
#include "../native/features_logic.h"

static int bad, n;
#define CHECK(c) do { n++; if (!(c)) { bad++; printf("FAIL: line %d: %s\n", __LINE__, #c); } } while (0)

int main(int argc, char **argv)
{
    static char text[4096], out[4200];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    CHECK(f != NULL);
    if (f) text[fread(text, 1, sizeof text - 1, f)] = 0, fclose(f);
    CHECK(ft_read(text, FT_COOP) == 1 && ft_read(text, FT_GUNS) == 1);   /* a new installation has everything on */

    /* guns off, co-op on; back again: byte for byte the same file */
    CHECK(ft_write(text, FT_GUNS, 0, out, sizeof out) && ft_read(out, FT_GUNS) == 0 && ft_read(out, FT_COOP) == 1);
    static char again[4200];
    CHECK(ft_write(out, FT_GUNS, 1, again, sizeof again) && !strcmp(again, text));
    /* co-op off, guns on */
    CHECK(ft_write(text, FT_COOP, 0, out, sizeof out) && ft_read(out, FT_COOP) == 0 && ft_read(out, FT_GUNS) == 1);

    CHECK(ft_read("[A]\r\n Secondary_Weapons = FALSE ; why\r\ncoop=True", FT_GUNS) == 0);
    CHECK(ft_read("[A]\r\nsecondary_weapons=false\r\ncoop=True", FT_COOP) == 1);
    CHECK(ft_read(";coop=false\n#coop=false\nmy_coop=false\ncoop_x=false\n", FT_COOP) == -1);
    CHECK(ft_read("coop=\nsecondary_weapons=0", FT_COOP) == -1 && ft_read("coop=maybe", FT_COOP) == -1 && ft_read("", FT_COOP) == -1);
    CHECK(ft_read("coop=\nsecondary_weapons=0", FT_GUNS) == 0);
    CHECK(ft_write("secondary_weapons = True ; note\ncoop=true", FT_GUNS, 0, out, sizeof out) && !strcmp(out, "secondary_weapons = false ; note\ncoop=true"));
    CHECK(!ft_write("coop=true", FT_GUNS, 0, out, sizeof out) && !ft_write(text, FT_GUNS, 0, out, 10));

    /* the support characters' own healing: as in the game unless the file, or in a session the host, says no */
    CHECK(ft_read(text, FT_HEAL) == 1);
    CHECK(ft_heal(0, 0, 1) && ft_heal(0, 0, -1) && !ft_heal(0, 0, 0));
    CHECK(ft_heal(1, 0, 0) && !ft_heal(1, CP_SESS_NOHEAL, 1));

    /* the menu and the manager on the same switch */
    int level = 2, part = 1;
    ft_guns_set(&level, &part, 0);
    CHECK(ft_guns(level, part) == 0 && level == 2);
    part = 1;   /* the box ticked in the manager */
    CHECK(ft_guns(level, part) == 2);
    level = 0, part = 0;
    ft_guns_set(&level, &part, 1);
    CHECK(ft_guns(level, part) == 1);
    level = 1, part = -1;   /* no file: only rev2_coop.ini */
    CHECK(ft_guns(level, part) == 1);
    ft_guns_set(&level, &part, 0);
    CHECK(ft_guns(level, part) == 0 && level == 0 && part == -1);
    ft_guns_set(&level, &part, 1);
    CHECK(ft_guns(level, part) == 1);
    printf("test_features: %d checks, %d failed\n", n, bad);
    return bad != 0;
}
