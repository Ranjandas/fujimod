/* X-E1 2.71 settings probe: reports changed words of chosen firmware objects
   in the EXIF Software text.

   The metadata setup that calls the probe runs about 8 times per photo, and the
   photo keeps the text of one of those calls. So the probe only compares on
   calls from one caller (the "gate"): the caller of call number `gate_call`.

   Output: "<call>/<caller low 16 bits> <entries> [+n]". An entry is
   "<region><offset>:<old>><new>" in hex ("-" for small negatives). Changes
   found on a gated call wait in a queue and are shown oldest first, a few per
   photo; "+n" counts the rest, and "!" means
   the queue overflowed since the last report (some changes were not kept). A word that changes a second time is noise: it
   leaves the queue and is never reported again. "R<r>@<base>" reports a
   region's object address when it is first seen or changes. */
typedef unsigned int u32;

#define MAX_TEXT 43 /* the Software field holds 44 bytes with its NUL */
#define QUEUE 56

struct region { u32 pointer; u32 offset; u32 size; };

struct config {
    u32 magic;              /* 'PRB2' */
    u32 snapshot;           /* address of the snapshot buffer */
    u32 snapshot_size;
    u32 seen;               /* address of the changed-once bitmap */
    u32 noise;              /* address of the changed-twice bitmap */
    u32 queue;              /* address of the pending queue, QUEUE * 12 bytes */
    u32 gate_call;
    u32 count;
    struct region regions[14];
    u32 watch_count;        /* when nonzero: print these words instead of changes */
    struct { u32 pointer; u32 offset; } watch[12];
    u32 apply_count;        /* written once, on the first gated call (the first photo) */
    struct { u32 pointer; u32 offset; u32 mask; u32 value; } apply[8];
};

__attribute__((section(".config"), used))
struct config probe_config = {
    0x32425250, 0x01439f60, 0x3400, 0x01439c00, 0x01439db0, 0x0143d360, 5,
#ifdef WIDE
    13,
    {{0x009d01d8, 0, 0x400}, {0x009d024c, 0, 0x400},
     {0x009d01e4, 0, 0x400}, {0x009d0274, 0, 0x400}, {0x009d01dc, 0, 0x400},
     {0x009d0248, 0, 0x400}, {0x009d01ec, 0, 0x400}, {0x009d0278, 0, 0x400},
     {0x009d01e8, 0, 0x400}, {0x009d01e0, 0, 0x400}, {0x009d0204, 0, 0x400},
     {0x009d0250, 0, 0x400}, {0x009d0254, 0, 0x400}},
#else
    2,
    {{0x009d0244, 0, 0x600}, {0x009d01d8, 0x3000, 0x2e00}},
#endif
#ifdef WATCH
    /* Live C1..C7: 7 packed bytes each at 0x9C5764 + record 1 * 0x12A + 0xE8
       (C1 = 0x9C5976); 0x861318 is only the factory default table. */
    4, {{0, 0x9c5974}, {0, 0x9c5978}, {0, 0x9c597c}, {0, 0x9c5980}},
#else
    0, {{0, 0}},
#endif
#ifdef APPLY
    /* Velvia, WB shift R +3 / B -2 (all three copies), High ISO NR +2. */
    8, {{0x009d0244, 0x128, 0xffffffff, 3},
        {0x009d0244, 0xdc, 0xffffffff, 3}, {0x009d0244, 0xe4, 0xffffffff, 3},
        {0x009d0244, 0xec, 0xffffffff, 3}, {0x009d0244, 0xe0, 0xffffffff, 0xfffffffe},
        {0x009d0244, 0xe8, 0xffffffff, 0xfffffffe}, {0x009d0244, 0xf0, 0xffffffff, 0xfffffffe},
        {0x009d01e8, 0x154, 0xe0000000, 0x80000000}},
#endif
};

struct pending { u32 index; u32 was; u32 now; };

__attribute__((section(".data.probe"))) static u32 calls = 0;
__attribute__((section(".data.probe"))) static u32 gate = 0;
__attribute__((section(".data.probe"))) static u32 queued = 0;
__attribute__((section(".data.probe"))) static u32 dropped = 0;
__attribute__((section(".data.probe"))) static u32 bases[14] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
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

static char *fixed(char *out, u32 v, int digits) {
    for (int shift = 4 * (digits - 1); shift >= 0; shift -= 4) *out++ = digit((v >> shift) & 15);
    return out;
}

static void copy(char *to, const char *from) {
    int i = 0;
    for (; i < MAX_TEXT && from[i]; i++) to[i] = from[i];
    to[i] = 0;
}

__attribute__((section(".entry"), used, noinline))
void probe(char *text, u32 caller) {
    struct config *c = &probe_config;
    u32 *snap = (u32 *)c->snapshot;
    u32 *seen = (u32 *)c->seen;
    u32 *noise = (u32 *)c->noise;
    struct pending *queue = (struct pending *)c->queue;
    u32 limit = c->snapshot_size / 4;
    char buffer[96];
    char *out = buffer;

    if (++calls == 1)
        for (u32 i = 0; i <= limit / 32; i++) { seen[i] = 0; noise[i] = 0; }
    if (calls == c->gate_call) {
        gate = caller;
        for (u32 i = 0; i < c->apply_count && i < 8; i++) {
            u32 base = *(volatile u32 *)c->apply[i].pointer;
            if (base == 0) continue;
            volatile u32 *at = (volatile u32 *)(base + c->apply[i].offset);
            *at = (*at & ~c->apply[i].mask) | c->apply[i].value;
        }
    }
    if (calls > 1 && caller != gate) {
        /* Not the gated caller: keep the last report so whichever call the photo uses shows it. */
        if (last[0]) copy(text, last);
        else { out = hex(out, calls); *out = 0; copy(text, buffer); }
        return;
    }

    out = hex(out, calls);
    if (c->watch_count) {
        /* Watch mode: "<call>:" then each watched word, in hex ("-" for small negatives). */
        *out++ = ':';
        for (u32 i = 0; i < c->watch_count && i < 12; i++) {
            /* pointer 0: offset is an absolute address */
            u32 base = c->watch[i].pointer ? *(volatile u32 *)c->watch[i].pointer : 0;
            char entry[16], *e = entry;
            if (base == 0 && c->watch[i].pointer) *e++ = '?';
            else e = value(e, *(volatile u32 *)(base + c->watch[i].offset));
            *e++ = ' ';
            if (out - buffer + (e - entry) > MAX_TEXT) break;
            for (char *p = entry; p < e; p++) *out++ = *p;
        }
        *out = 0;
        copy(text, buffer);
        copy(last, buffer);
        return;
    }
    *out++ = '/';
    out = fixed(out, caller, 4);
    *out++ = ' ';

    u32 index = 0;
    for (u32 r = 0; r < c->count && r < 14; r++) {
        const struct region *g = &c->regions[r];
        u32 base = *(volatile u32 *)g->pointer;
        u32 capture = base != bases[r];
        if (capture) {
            bases[r] = base;
            if (out - buffer + 12 <= MAX_TEXT) {
                *out++ = 'R'; *out++ = digit(r); *out++ = '@';
                out = hex(out, base); *out++ = ' ';
            }
        }
        for (u32 at = 0; at < g->size && index < limit; at += 4, index++) {
            if (base == 0) continue;
            u32 now = *(volatile u32 *)(base + g->offset + at);
            u32 bit = 1u << (index & 31), word = index >> 5;
            if (capture) { snap[index] = now; seen[word] &= ~bit; noise[word] &= ~bit; continue; }
            u32 was = snap[index];
            if (now == was) continue;
            snap[index] = now;
            if (noise[word] & bit) continue;
            if (seen[word] & bit) { noise[word] |= bit; continue; }
            seen[word] |= bit;
            if (queued < QUEUE) { queue[queued].index = index; queue[queued].was = was; queue[queued].now = now; queued++; }
            else dropped++;
        }
    }

    /* Show queued changes that are not noise, oldest first. */
    u32 keep = 0;
    for (u32 q = 0; q < queued; q++) {
        struct pending p = queue[q];
        if (noise[p.index >> 5] & (1u << (p.index & 31))) continue;
        u32 r = 0, start = 0;
        while (r + 1 < c->count && p.index >= start + c->regions[r].size / 4) { start += c->regions[r].size / 4; r++; }
        char entry[32], *e = entry;
        *e++ = digit(r);
        e = fixed(e, c->regions[r].offset + (p.index - start) * 4, 4);
        *e++ = ':';
        e = value(e, p.was);
        *e++ = '>';
        e = value(e, p.now);
        *e++ = ' ';
        if (out - buffer + (e - entry) <= MAX_TEXT - 4) {
            for (char *s = entry; s < e; s++) *out++ = *s;
        } else {
            queue[keep++] = p;
        }
    }
    queued = keep;
    if (queued) { *out++ = '+'; out = hex(out, queued); }
    if (dropped) { *out++ = '!'; dropped = 0; }
    *out = 0;
    copy(text, buffer);
    copy(last, buffer);
}
