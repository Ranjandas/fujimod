/* X-E1 2.71 settings probe: reports changed words of chosen firmware objects
   in the EXIF Software text. Runs from the camera's per-capture metadata setup.
   Output: "<call> <entries>" where an entry is "<region><offset>:<old>><new>",
   values in hex ("-" for small negatives). "+n" = n more changes shown next time,
   "<call>=<earlier report>" = nothing new since that report, "R<r>@<base>" = the
   region was (re)captured at that object address. */
typedef unsigned int u32;

#define MAX_TEXT 43 /* the Software field holds 44 bytes with its NUL */

struct region { u32 pointer; u32 offset; u32 size; };

/* Placed at a fixed address so a card builder can find and change it. */
struct config {
    u32 magic;              /* 'PRB1' */
    u32 snapshot;           /* address of the snapshot buffer */
    u32 snapshot_size;
    u32 seen;               /* address of the changed-once bitmap */
    u32 noise;              /* address of the changed-twice bitmap */
    u32 count;
    struct region regions[4];
};

__attribute__((section(".config"), used))
struct config probe_config = {
    0x31425250, 0x01439d00, 0x3900, 0x01439900, 0x01439b00, 2,
    {{0x009d0244, 0, 0x600}, {0x009d01d8, 0x3000, 0x3000}, {0,0,0}, {0,0,0}},
};

__attribute__((section(".data.probe"))) static u32 calls = 0;
__attribute__((section(".data.probe"))) static u32 bases[4] = {0, 0, 0, 0};
__attribute__((section(".data.probe"))) static char last[MAX_TEXT + 1] = {0};

static char digit(u32 nibble) { return (char)(nibble < 10 ? '0' + nibble : 'A' + nibble - 10); }

static char *hex(char *out, u32 value) {
    int shift = 28;
    while (shift > 0 && ((value >> shift) & 15) == 0) shift -= 4;
    for (; shift >= 0; shift -= 4) *out++ = digit((value >> shift) & 15);
    return out;
}

static char *value(char *out, u32 v) {
    if (v >= 0xffff0000u) { *out++ = '-'; v = 0u - v; }
    return hex(out, v);
}

static char *fixed4(char *out, u32 v) {
    for (int shift = 12; shift >= 0; shift -= 4) *out++ = digit((v >> shift) & 15);
    return out;
}

static void copy(char *to, const char *from) {
    int i = 0;
    for (; i < MAX_TEXT && from[i]; i++) to[i] = from[i];
    to[i] = 0;
}

__attribute__((section(".entry"), used, noinline))
void probe(char *text) {
    struct config *c = &probe_config;
    u32 *snap = (u32 *)c->snapshot;
    u32 *seen = (u32 *)c->seen;
    u32 *noise = (u32 *)c->noise;
    u32 limit = c->snapshot_size / 4;
    u32 index = 0, hidden = 0, shown = 0;
    char buffer[96];
    char *out = buffer;
    if (++calls == 1)
        for (u32 i = 0; i <= limit / 32; i++) { seen[i] = 0; noise[i] = 0; }
    out = hex(out, calls);
    *out++ = ' ';
    for (u32 r = 0; r < c->count && r < 4; r++) {
        const struct region *g = &c->regions[r];
        u32 base = *(volatile u32 *)g->pointer;
        u32 capture = base != bases[r];
        if (capture) {
            bases[r] = base;
            if (out - buffer + 11 <= MAX_TEXT) {
                *out++ = 'R'; *out++ = digit(r); *out++ = '@';
                out = hex(out, base); *out++ = ' ';
                shown++;
            }
        }
        for (u32 at = 0; at < g->size && index < limit; at += 4, index++) {
            if (base == 0) continue;
            u32 now = *(volatile u32 *)(base + g->offset + at);
            u32 bit = 1u << (index & 31), word = index >> 5;
            if (capture) { snap[index] = now; seen[word] &= ~bit; noise[word] &= ~bit; continue; }
            u32 was = snap[index];
            if (now == was) continue;
            if (noise[word] & bit) { snap[index] = now; continue; }
            if (seen[word] & bit) { noise[word] |= bit; snap[index] = now; continue; }
            char entry[32], *e = entry;
            *e++ = digit(r);
            e = fixed4(e, g->offset + at);
            *e++ = ':';
            e = value(e, was);
            *e++ = '>';
            e = value(e, now);
            *e++ = ' ';
            if (out - buffer + (e - entry) > MAX_TEXT - 4) { hidden++; continue; }
            seen[word] |= bit;
            snap[index] = now;
            for (char *p = entry; p < e; p++) *out++ = *p;
            shown++;
        }
    }
    if (shown == 0 && hidden == 0 && last[0]) {
        /* Nothing new: repeat the last report, marked with this call's number. */
        out = buffer;
        out = hex(out, calls);
        *out++ = '=';
        for (int i = 0; last[i] && out - buffer < MAX_TEXT; i++) *out++ = last[i];
        *out = 0;
        copy(text, buffer);
        return;
    }
    if (hidden) { *out++ = '+'; out = hex(out, hidden); }
    *out = 0;
    copy(text, buffer);
    copy(last, buffer);
}
