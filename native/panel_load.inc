/* panel_load.inc: the resources of an item's unit, asked for and checked the way sPlayer does (0x6E97D0 / 0x6E74B0) but without the voice arcs those two
 * add for every id: uPl[Stream]Voice<id> exists for characters only, so for a weapon the game's own "loaded" answer is never yes. Included by panel.inc. */
#define PN_DEP_LIST 0x1558270u       /* the dependency queue of an item key */
#define PN_DEP_ADD 0x46B640u         /* thiscall (type, id, sub): queues them */
#define PN_DEP_TAKE 0x46B560u        /* thiscall (int *type, int *id, int *sub): pops one, -1 when empty */
#define PN_RES_ENTRY 0xB5B4C0u       /* cdecl (item key): the table entry, +4 = the arc's name */
#define PN_RES_MGR 0x15DE7DCu
#define PN_RES_REQUEST 0xA399F0u     /* vtable +0x3C (DTI, path) */
#define PN_RES_LOADED 0xA3BAA0u      /* vtable +0x48 (DTI, path) */
#define PN_RES_DTI 0x15E031Cu
#define PN_DEPS 8

static int pn_loader_ok(void)
{
    static const struct { unsigned at; unsigned char b[8]; } want[] = {
        {PN_DEP_ADD, {0x8B, 0x15, 0x20, 0xD1, 0x57, 0x01, 0x53, 0x55}},
        {PN_DEP_TAKE, {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57}},
        {PN_RES_ENTRY, {0x8B, 0x4C, 0x24, 0x04, 0x0F, 0xB6, 0xC1, 0x8B}},
        {PN_RES_REQUEST, {0x55, 0x56, 0x68, 0xC8, 0xFF, 0x57, 0x01, 0x8B}},
        {PN_RES_LOADED, {0x51, 0x53, 0x8B, 0xD9, 0x56, 0x8B, 0xB3, 0x58}},
    };
    for (unsigned i = 0; i < sizeof want / sizeof want[0]; i++) {
        unsigned char cur[8] = {0};
        if (!r2_safe_read((void *)want[i].at, cur, sizeof cur) || memcmp(cur, want[i].b, sizeof cur)) return 0;
    }
    unsigned mgr = rd32(PN_RES_MGR), vt = mgr ? rd32(mgr) : 0;
    return vt && rd32(PN_DEP_LIST) && rd32(vt + 0x3C) == PN_RES_REQUEST && rd32(vt + 0x48) == PN_RES_LOADED;
}

/* the item's own key and its dependencies' */
static int pn_res_keys(unsigned key, unsigned out[PN_DEPS + 1])
{
    unsigned list = rd32(PN_DEP_LIST), add[4] = {list, key >> 24, (key >> 8) & 0xFFFF, key & 0xFF};
    int n = 0;
    out[n++] = key;
    do_call(2, PN_DEP_ADD, add, 4);
    for (int i = 0; i < 32; i++) {   /* the queue holds 16: drained whole even past PN_DEPS */
        unsigned type = ~0u, id = ~0u, sub = ~0u, take[4] = {list, (unsigned)&type, (unsigned)&id, (unsigned)&sub};
        do_call(2, PN_DEP_TAKE, take, 4);
        if (type == ~0u || id == ~0u || sub == ~0u) break;
        if (n <= PN_DEPS) out[n++] = (type << 16 | (id & 0xFFFF)) << 8 | (sub & 0xFF);
    }
    return n;
}

static int pn_res_path(unsigned key, char *out, size_t size)
{
    unsigned entry = do_call(0, PN_RES_ENTRY, &key, 1), name = entry ? rd32(entry + 4) : 0;
    char text[64] = {0};
    for (unsigned i = 0; name && i + 1 < sizeof text; i++)
        if (!r2_safe_read((void *)(name + i), text + i, 1) || !text[i]) break;
    if (!text[0]) return 0;
    snprintf(out, size, "arc\\DX9NEXT\\%s", text);
    return 1;
}

/* 1 = every arc of the item is loaded. request: ask for the missing ones (once per give: each ask allocates in the engine);
 * missing: the first arc still not there */
static int pn_res_check(unsigned item_key, int request, char *missing, size_t size)
{
    unsigned keys[PN_DEPS + 1], mgr = rd32(PN_RES_MGR);
    int n = pn_res_keys(item_key, keys), all = 1;
    missing[0] = 0;
    for (int i = 0; i < n; i++) {
        char path[96];
        if (!pn_res_path(keys[i], path, sizeof path)) {
            if (all) snprintf(missing, size, "no table entry for key %08x", keys[i]);
            all = 0;
            continue;
        }
        unsigned a[3] = {mgr, PN_RES_DTI, (unsigned)path};
        if (do_call(2, PN_RES_LOADED, a, 3) & 0xFF) continue;
        if (request) do_call(2, PN_RES_REQUEST, a, 3);
        if (all) snprintf(missing, size, "%s", path);
        all = 0;
    }
    return all;
}
