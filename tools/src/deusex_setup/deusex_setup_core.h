/* Deus Ex setup for Wine-NX: the byte work, with no Windows calls, so that
 * test_core.c can check it on a computer against the Python tools it mirrors
 * (tools/fire_smc.py, make_pack.py's patch_ini and translate_mod_package).
 *
 * Every input is a known file (Deus Ex GOTY 1.112fm, DXController 1.6.1), checked
 * by SHA-256 before it is touched, and every output is checked the same way
 * against the file that was tested on the console. */
#include <stddef.h>
#include <stdint.h>

/* ---- SHA-256 ---- */

static const uint32_t sha256_k[64] =
{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_block( uint32_t h[8], const uint8_t *p )
{
    uint32_t w[64], a, b, c, d, e, f, g, k, t1, t2;
    unsigned int i;

    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (i = 16; i < 64; i++)
        w[i] = w[i - 16] + (ROR32(w[i - 15], 7) ^ ROR32(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] +
               (ROR32(w[i - 2], 17) ^ ROR32(w[i - 2], 19) ^ (w[i - 2] >> 10));
    a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4]; f = h[5]; g = h[6]; k = h[7];
    for (i = 0; i < 64; i++)
    {
        t1 = k + (ROR32(e, 6) ^ ROR32(e, 11) ^ ROR32(e, 25)) + ((e & f) ^ (~e & g)) + sha256_k[i] + w[i];
        t2 = (ROR32(a, 2) ^ ROR32(a, 13) ^ ROR32(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
}

static void sha256( const uint8_t *data, size_t size, uint8_t out[32] )
{
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    uint8_t tail[128];
    size_t done = 0, rest, i;
    uint32_t bits_hi = (uint32_t)(size >> 29), bits_lo = (uint32_t)(size << 3);

    for (; size - done >= 64; done += 64) sha256_block( h, data + done );
    rest = size - done;
    for (i = 0; i < sizeof(tail); i++) tail[i] = 0;
    for (i = 0; i < rest; i++) tail[i] = data[done + i];
    tail[rest] = 0x80;
    i = rest < 56 ? 64 : 128;
    tail[i - 8] = (uint8_t)(bits_hi >> 24); tail[i - 7] = (uint8_t)(bits_hi >> 16);
    tail[i - 6] = (uint8_t)(bits_hi >> 8);  tail[i - 5] = (uint8_t)bits_hi;
    tail[i - 4] = (uint8_t)(bits_lo >> 24); tail[i - 3] = (uint8_t)(bits_lo >> 16);
    tail[i - 2] = (uint8_t)(bits_lo >> 8);  tail[i - 1] = (uint8_t)bits_lo;
    sha256_block( h, tail );
    if (i == 128) sha256_block( h, tail + 64 );
    for (i = 0; i < 8; i++)
    {
        out[i * 4] = (uint8_t)(h[i] >> 24); out[i * 4 + 1] = (uint8_t)(h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(h[i] >> 8); out[i * 4 + 3] = (uint8_t)h[i];
    }
}

/* data has the SHA-256 written as 64 lowercase hex digits */
static int sha256_is( const uint8_t *data, size_t size, const char *hex )
{
    static const char digits[] = "0123456789abcdef";
    uint8_t digest[32];
    unsigned int i;

    sha256( data, size, digest );
    for (i = 0; i < 32; i++)
        if (hex[i * 2] != digits[digest[i] >> 4] || hex[i * 2 + 1] != digits[digest[i] & 15]) return 0;
    return 1;
}

/* ---- little-endian fields ---- */

static uint32_t rd16( const uint8_t *p ) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t rd32( const uint8_t *p ) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr16( uint8_t *p, uint32_t v ) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32( uint8_t *p, uint32_t v ) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void put_bytes( uint8_t *dst, const void *src, size_t size )
{
    const uint8_t *s = (const uint8_t *)src;
    while (size--) *dst++ = *s++;
}

/* ---- Fire.dll: tools/fire_smc.py, step for step ----
 *
 * Fire.dll draws water and fire with x86 loops in its .data section that rewrite
 * their own instructions. Wine-NX's Box64 only notices changed code when the
 * program calls FlushInstructionCache, so the loops ran a stale translation and
 * crashed loading Liberty Island. The patched DLL calls FlushInstructionCache
 * before each of the rewritten routines (through thunks in a new section) and keeps
 * the two per-row loop bounds in variables instead of in the instructions. */

#define FIRE_STOCK_SHA   "64bdcd86329f205fbae1a1bbc55dfcc8d14de23be9b9c35331ff06ff03644d28"
#define FIRE_FIXED_SHA   "d935605608ad52a6292b82cf209f608060c55d2bee34df9f072045afc1713a49"
#define FIRE_SIZE        0x1a000
#define FIRE_FIXED_SIZE  0x1b000
#define FIRE_MAX_RELOCS  4096

#define FIRE_BASE        0x10500000
#define FIRE_CODE_LO     0x156a0
#define FIRE_CODE_HI     0x17208
#define FIRE_NEW_RVA     0x1c000
#define FIRE_NEW_SIZE    0x1000
#define FIRE_VARS        FIRE_NEW_RVA
#define FIRE_IMPORTS     (FIRE_NEW_RVA + 0x10)
#define FIRE_ILT         (FIRE_NEW_RVA + 0x80)
#define FIRE_IAT         (FIRE_NEW_RVA + 0x88)
#define FIRE_HINTNAME    (FIRE_NEW_RVA + 0x90)
#define FIRE_DLLNAME     (FIRE_NEW_RVA + 0xb0)
#define FIRE_FLUSH       (FIRE_NEW_RVA + 0x100)
#define FIRE_THUNKS      (FIRE_NEW_RVA + 0x140)

/* call rel32 sites (RVA of the E8) and the routine each calls, by site */
static const uint32_t fire_calls[14][2] =
{
    { 0x15700, 0x157e4 }, { 0x15726, 0x157e4 }, { 0x15752, 0x157e4 }, { 0x15923, 0x15990 },
    { 0x15949, 0x15990 }, { 0x15d50, 0x15e40 }, { 0x15d76, 0x15e40 }, { 0x15da2, 0x15e40 },
    { 0x15f8f, 0x16000 }, { 0x15fb5, 0x16000 }, { 0x164a4, 0x164c3 }, { 0x164bd, 0x1671c },
    { 0x16d23, 0x16f9c }, { 0x16d42, 0x16d48 },
};
/* cmp ebp, imm32 with a per-row bound, and the absolute references to its immediate */
static const uint32_t fire_bound_cmp[2] = { 0x16969, 0x171e9 };
static const uint32_t fire_bound_refs[2][3] = { { 0x1649a, 0x16727, 0 }, { 0x16d06, 0x16d2f, 0x16fa7 } };

struct pe_view
{
    uint8_t *d;
    uint32_t pe, opt, dirs, sechdr, nsec;
};

/* file offset of an RVA, or 0 when no section holds it */
static uint32_t pe_off( const struct pe_view *v, uint32_t rva )
{
    uint32_t i;

    for (i = 0; i < v->nsec; i++)
    {
        const uint8_t *s = v->d + v->sechdr + i * 40;
        uint32_t vsize = rd32( s + 8 ), va = rd32( s + 12 ), rawsize = rd32( s + 16 ), raw = rd32( s + 20 );
        if (va <= rva && rva < va + (vsize > rawsize ? vsize : rawsize)) return rva - va + raw;
    }
    return 0;
}

/* Writes the patched DLL (FIRE_FIXED_SIZE bytes) to out; relocs is scratch for
 * FIRE_MAX_RELOCS entries. Returns 0, or the number of the check that failed. */
static int fire_patch( const uint8_t *in, uint32_t size, uint8_t *out, uint32_t *relocs )
{
    static const uint8_t flush_head[] = { 0x9c, 0x60, 0xe8, 0, 0, 0, 0, 0x5b };
    struct pe_view v;
    uint32_t i, j, n, p, end, isize, irva, rrva, rsize, nrelocs = 0, reloc_sec = 0, total, here, blob;
    uint8_t *s;

    if (size != FIRE_SIZE || !sha256_is( in, size, FIRE_STOCK_SHA )) return 1;
    for (i = 0; i < FIRE_FIXED_SIZE; i++) out[i] = i < size ? in[i] : 0;
    v.d = out;
    v.pe = rd32( out + 0x3c );
    v.nsec = rd16( out + v.pe + 6 );
    v.opt = v.pe + 24;
    v.dirs = v.opt + 96;
    v.sechdr = v.opt + rd16( out + v.pe + 20 );
    if (rd32( out + v.opt + 28 ) != FIRE_BASE || rd32( out + v.opt + 56 ) != FIRE_NEW_RVA ||
        v.sechdr + (v.nsec + 1) * 40 > rd32( out + v.opt + 60 )) return 2;

    /* the added section, one page at the end of the file */
    s = out + v.sechdr + v.nsec * 40;
    put_bytes( s, ".nxsmc\0\0", 8 );
    wr32( s + 8, FIRE_NEW_SIZE ); wr32( s + 12, FIRE_NEW_RVA ); wr32( s + 16, FIRE_NEW_SIZE ); wr32( s + 20, FIRE_SIZE );
    wr32( s + 24, 0 ); wr32( s + 28, 0 ); wr32( s + 32, 0 ); wr32( s + 36, 0xe0000060 );
    v.nsec++;
    wr16( out + v.pe + 6, v.nsec );
    wr32( out + v.opt + 56, FIRE_NEW_RVA + FIRE_NEW_SIZE );

    /* imports: the stock descriptors, then KERNEL32!FlushInstructionCache */
    irva = rd32( out + v.dirs + 8 ); isize = rd32( out + v.dirs + 12 );
    if (isize != 4 * 20 || !(p = pe_off( &v, irva ))) return 3;
    for (i = 0; i < 20; i++) if (out[p + 60 + i]) return 3;
    put_bytes( out + pe_off( &v, FIRE_IMPORTS ), out + p, 60 );
    s = out + pe_off( &v, FIRE_IMPORTS ) + 60;
    wr32( s, FIRE_ILT ); wr32( s + 4, 0 ); wr32( s + 8, 0 ); wr32( s + 12, FIRE_DLLNAME ); wr32( s + 16, FIRE_IAT );
    for (i = 20; i < 40; i++) s[i] = 0;
    wr32( out + pe_off( &v, FIRE_ILT ), FIRE_HINTNAME ); wr32( out + pe_off( &v, FIRE_ILT ) + 4, 0 );
    wr32( out + pe_off( &v, FIRE_IAT ), FIRE_HINTNAME ); wr32( out + pe_off( &v, FIRE_IAT ) + 4, 0 );
    put_bytes( out + pe_off( &v, FIRE_HINTNAME ), "\0\0FlushInstructionCache", 24 );
    put_bytes( out + pe_off( &v, FIRE_DLLNAME ), "KERNEL32.dll", 13 );
    wr32( out + v.dirs + 8, FIRE_IMPORTS ); wr32( out + v.dirs + 12, 5 * 20 );

    /* flush routine: pushfd; pushad; call $+5; pop ebx; push size; lea eax, [ebx + routines];
     * push eax; push -1; call [ebx + FlushInstructionCache]; popad; popfd; ret */
    here = FIRE_FLUSH + 7;
    s = out + pe_off( &v, FIRE_FLUSH );
    put_bytes( s, flush_head, sizeof(flush_head) );
    s[8] = 0x68; wr32( s + 9, FIRE_CODE_HI - FIRE_CODE_LO );
    s[13] = 0x8d; s[14] = 0x83; wr32( s + 15, FIRE_CODE_LO - here );
    s[19] = 0x50; s[20] = 0x6a; s[21] = 0xff;
    s[22] = 0xff; s[23] = 0x93; wr32( s + 24, FIRE_IAT - here );
    s[28] = 0x61; s[29] = 0x9d; s[30] = 0xc3;

    /* thunks: call flush; jmp routine */
    for (n = 0; n < 14; n++)
    {
        uint32_t site = fire_calls[n][0], target = fire_calls[n][1], thunk = FIRE_THUNKS + 16 * n;
        uint8_t *at = out + pe_off( &v, site );
        if (at[0] != 0xe8 || site + 5 + rd32( at + 1 ) != target) return 4;
        s = out + pe_off( &v, thunk );
        s[0] = 0xe8; wr32( s + 1, FIRE_FLUSH - (thunk + 5) );
        s[5] = 0xe9; wr32( s + 6, target - (thunk + 10) );
        wr32( at + 1, thunk - (site + 5) );
    }

    /* per-row bounds into variables */
    for (n = 0; n < 2; n++)
    {
        uint32_t cmp = fire_bound_cmp[n], var = FIRE_VARS + 4 * n;
        uint8_t *at = out + pe_off( &v, cmp );
        if (at[0] != 0x81 || at[1] != 0xfd || rd32( at + 2 )) return 5;
        for (j = 0; j < 3 && fire_bound_refs[n][j]; j++)
        {
            uint8_t *ref = out + pe_off( &v, fire_bound_refs[n][j] );
            if (rd32( ref ) != FIRE_BASE + cmp + 2) return 5;
            wr32( ref, FIRE_BASE + var );
        }
        at[0] = 0x3b; at[1] = 0x2d; wr32( at + 2, FIRE_BASE + var );
    }

    /* relocations: the stock ones plus the two new operands, blocks rebuilt */
    rrva = rd32( out + v.dirs + 40 ); rsize = rd32( out + v.dirs + 44 );
    p = pe_off( &v, rrva ); end = p + rsize;
    while (p < end)
    {
        uint32_t page = rd32( out + p ), bsize = rd32( out + p + 4 );
        if (bsize < 8 || p + bsize > end) return 6;
        for (i = 0; i < (bsize - 8) / 2; i++)
        {
            uint32_t e = rd16( out + p + 8 + 2 * i );
            if (e >> 12 == 3)
            {
                if (nrelocs >= FIRE_MAX_RELOCS - 2) return 6;
                relocs[nrelocs++] = page + (e & 0xfff);
            }
            else if (e >> 12) return 6;
        }
        p += bsize;
    }
    for (n = 0; n < 2; n++)
    {
        for (i = 0; i < nrelocs; i++) if (relocs[i] == fire_bound_cmp[n] + 2) return 6;
        relocs[nrelocs++] = fire_bound_cmp[n] + 2;
    }
    for (i = 1; i < nrelocs; i++)                       /* insertion sort */
    {
        uint32_t r = relocs[i];
        for (j = i; j && relocs[j - 1] > r; j--) relocs[j] = relocs[j - 1];
        relocs[j] = r;
    }
    for (i = 0; i < v.nsec; i++)
    {
        s = out + v.sechdr + i * 40;
        if (s[0] == '.' && s[1] == 'r' && s[2] == 'e' && s[3] == 'l' && s[4] == 'o' && s[5] == 'c' && !s[6]) reloc_sec = i + 1;
    }
    if (!reloc_sec) return 7;
    s = out + v.sechdr + (reloc_sec - 1) * 40;
    if (rd32( s + 12 ) != rrva) return 7;
    {
        uint8_t *raw = out + rd32( s + 20 );
        uint32_t rawsize = rd32( s + 16 ), pos = 0;

        for (i = 0; i < nrelocs;)
        {
            uint32_t page = relocs[i] & ~0xfffu, count = 0, block = pos;
            for (j = i; j < nrelocs && (relocs[j] & ~0xfffu) == page; j++) count++;
            if (pos + 8 + 2 * (count + (count & 1)) > rawsize) return 7;
            pos += 8;
            for (; i < j; i++) { wr16( raw + pos, 0x3000 | (relocs[i] & 0xfff) ); pos += 2; }
            if (count & 1) { wr16( raw + pos, 0 ); pos += 2; }
            wr32( raw + block, page ); wr32( raw + block + 4, pos - block );
        }
        blob = pos;
        for (; pos < rawsize; pos++) raw[pos] = 0;
    }
    wr32( out + v.dirs + 44, blob );
    wr32( s + 8, blob );

    /* PE checksum */
    wr32( out + v.opt + 64, 0 );
    total = 0;
    for (i = 0; i < FIRE_FIXED_SIZE; i += 2)
    {
        total += rd16( out + i );
        total = (total & 0xffff) + (total >> 16);
    }
    total = (total & 0xffff) + (total >> 16);
    wr32( out + v.opt + 64, (total & 0xffff) + FIRE_FIXED_SIZE );
    return sha256_is( out, FIRE_FIXED_SIZE, FIRE_FIXED_SHA ) ? 0 : 8;
}

/* ---- DeusEx.rut_u for the mod: make_pack.py's translate_mod_package ----
 *
 * With Language=rut the engine loads DeusEx.rut_u instead of DeusEx.u. The
 * translation's DeusEx.rut_u is the stock package with two objects' strings in
 * Russian (the InfoLink speaker names in DataLinkPlay's defaults, and the drone's
 * "Reconstruction will be complete in N seconds" in AugDrone.Active); the mod's
 * DXController.u cannot link to the stock package. The mod's DeusEx.u gets the same
 * strings: DataLinkPlay's 18 property tags are rebuilt from the translation's, with
 * the mod's own name numbers, and the drone's two string constants (same lengths)
 * are copied over. Offsets are those of the known files. */

#define RUT_TRANSLATION_SHA "53ee91531f1eab0ad7c80d00144852c2c5f064c5903f61904f4733b22bfe7845"
#define RUT_BUILT_SHA       "42da3601f1667549284f937c91ccb6995fff44691905cafb9ac1db61c1f03784"
#define MOD_DEUSEX_U_SHA    "d6e8b4f4543a79a9a81f77f474b7c2a9377779b80eaef8ffd458f9094482335a"
#define RUT_SIZE            5386972
#define MOD_U_SIZE          5420652

#define RUT_DATALINKPLAY    0x631f6    /* export data offsets */
#define MOD_DATALINKPLAY    0x6524f
#define DATALINKPLAY_FROM   746        /* the infoLinkNames .. EndTransmission tags within it */
#define DATALINKPLAY_TO     1290
#define RUT_AUGDRONE_ACTIVE 0xdcf69
#define MOD_AUGDRONE_ACTIVE 0x1fee1b

/* bytes of the UE1 compact index at p */
static uint32_t ci_len( const uint8_t *p )
{
    uint32_t n = 1;

    if (p[0] & 0x40) while (p[n++] & 0x80) if (n > 5) break;
    return n;
}

static uint32_t ci_value( const uint8_t *p, uint32_t *len )
{
    uint32_t v = p[0] & 0x3f, shift = 6, n = 1;

    if (p[0] & 0x40)
        for (;;)
        {
            uint8_t b = p[n++];
            v |= (uint32_t)(b & 0x7f) << shift;
            shift += 7;
            if (!(b & 0x80) || n > 5) break;
        }
    *len = n;
    return v;   /* string lengths are never negative */
}

struct ue_tag { uint32_t name_len, info, struct_at, struct_len, rest, end; };

/* One tagged property with a struct or string value at d + p, not past limit. */
static int ue_tag_parse( const uint8_t *d, uint32_t p, uint32_t limit, struct ue_tag *t )
{
    uint32_t q, type, count, i, len;

    t->name_len = ci_len( d + p );
    t->info = d[p + t->name_len];
    type = t->info & 0x0f;
    if (type != 10 && type != 13) return 0;
    q = p + t->name_len + 1;
    t->struct_at = q;
    t->struct_len = 0;
    if (type == 10) { t->struct_len = ci_len( d + q ); q += t->struct_len; }
    t->rest = q;
    switch (t->info >> 4 & 7) { case 5: q += 1; break; case 6: q += 2; break; case 7: q += 4; break; }
    if (t->info & 0x80) q += d[q] < 0x80 ? 1 : d[q] < 0xc0 ? 2 : 4;
    count = type == 10 ? 2 : 1;
    for (i = 0; i < count; i++)
    {
        uint32_t size = ci_value( d + q, &len );
        q += len + size;
        if (q > limit) return 0;
    }
    t->end = q;
    return 1;
}

/* out (MOD_U_SIZE bytes) = the mod's DeusEx.u with the translation's strings.
 * Returns 0, or the number of the check that failed. */
static int rut_build( const uint8_t *rut, uint32_t rut_size, const uint8_t *mod, uint32_t mod_size, uint8_t *out )
{
    uint32_t i, pr = RUT_DATALINKPLAY + DATALINKPLAY_FROM, pm = MOD_DATALINKPLAY + DATALINKPLAY_FROM, po;
    const uint32_t rend = RUT_DATALINKPLAY + DATALINKPLAY_TO, mend = MOD_DATALINKPLAY + DATALINKPLAY_TO;

    if (rut_size != RUT_SIZE || !sha256_is( rut, rut_size, RUT_TRANSLATION_SHA )) return 1;
    if (mod_size != MOD_U_SIZE || !sha256_is( mod, mod_size, MOD_DEUSEX_U_SHA )) return 2;
    for (i = 0; i < MOD_U_SIZE; i++) out[i] = mod[i];
    po = pm;
    while (pr < rend)
    {
        struct ue_tag r, m;
        if (pm >= mend || !ue_tag_parse( rut, pr, rend, &r ) || !ue_tag_parse( mod, pm, mend, &m ) ||
            (r.info & 0x0f) != (m.info & 0x0f)) return 3;
        for (i = 0; i < m.name_len; i++) out[po++] = mod[pm + i];
        out[po++] = (uint8_t)r.info;
        for (i = 0; i < m.struct_len; i++) out[po++] = mod[m.struct_at + i];
        for (i = r.rest; i < r.end; i++)
        {
            if (po >= mend) return 3;
            out[po++] = rut[i];
        }
        pr = r.end;
        pm = m.end;
    }
    if (pr != rend || pm != mend || po != mend) return 3;
    for (i = 0; i < 35; i++) out[MOD_AUGDRONE_ACTIVE + 55 + i] = rut[RUT_AUGDRONE_ACTIVE + 56 + i];
    for (i = 0; i < 8; i++) out[MOD_AUGDRONE_ACTIVE + 113 + i] = rut[RUT_AUGDRONE_ACTIVE + 115 + i];
    return sha256_is( out, MOD_U_SIZE, RUT_BUILT_SHA ) ? 0 : 4;
}

/* ---- ini files: make_pack.py's patch_ini ----
 *
 * Sets keys in sections and keeps the file's order, comments and line ends: a
 * key the section lacks goes after its last non-blank line (or at the end of the
 * file for the last section), a section the file lacks is added at the end. */

struct ini_key { const char *key, *value; };
struct ini_section { const char *name; const struct ini_key *keys; unsigned int count; };

#define INI_MAX_LINES 2048
#define INI_MAX_KEYS  64

struct ini_line { const uint8_t *p; uint32_t len; const struct ini_key *set; };

/* Python's str.isspace for Latin-1 */
static int ini_space( uint8_t c )
{
    return c == ' ' || (c >= 9 && c <= 13) || (c >= 0x1c && c <= 0x1f) || c == 0x85 || c == 0xa0;
}

static void ini_strip( const uint8_t **p, uint32_t *len )
{
    while (*len && ini_space( **p )) { (*p)++; (*len)--; }
    while (*len && ini_space( (*p)[*len - 1] )) (*len)--;
}

static int ini_same( const uint8_t *a, uint32_t len, const char *b, int nocase )
{
    uint32_t i;

    for (i = 0; i < len; i++)
    {
        uint8_t x = a[i], y = (uint8_t)b[i];
        if (!y) return 0;
        if (nocase)
        {
            if (x >= 'A' && x <= 'Z') x += 32;
            if (y >= 'A' && y <= 'Z') y += 32;
        }
        if (x != y) return 0;
    }
    return !b[len];
}

static uint32_t ini_str_len( const char *s ) { uint32_t n = 0; while (s[n]) n++; return n; }

/* the section of changes named by name/len, or -1 */
static int ini_find( const struct ini_section *changes, unsigned int count, const uint8_t *name, uint32_t len )
{
    unsigned int i;

    for (i = 0; i < count; i++) if (ini_same( name, len, changes[i].name, 0 )) return (int)i;
    return -1;
}

/* Returns the size written to out, or 0 when out or the line table is too small.
 * lines is scratch for INI_MAX_LINES entries. */
static uint32_t ini_patch( const uint8_t *in, uint32_t size, uint8_t *out, uint32_t cap,
                           const struct ini_section *changes, unsigned int count, struct ini_line *lines )
{
    /* markers, compared by address: an added section's header, and a header line */
    static const struct ini_key blank = { "[", "]" };
    static const struct ini_key header = { "[]", "" };
    uint8_t done[16][INI_MAX_KEYS], seen[16];
    uint32_t n = 0, i, j, start, eol_len = 1, pos = 0;
    int section = -1;
    const uint8_t *s, *bs;         /* the line in hand; bs/blen: scratch for blank-line checks */
    uint32_t slen, blen;

    if (count > 16) return 0;
    for (i = 0; i < count; i++) { seen[i] = 0; for (j = 0; j < INI_MAX_KEYS; j++) done[i][j] = 0; }
    for (i = 0; i + 1 < size; i++) if (in[i] == '\r' && in[i + 1] == '\n') { eol_len = 2; break; }

#define ADD_LINE( P, LEN, SET ) do { if (n >= INI_MAX_LINES) return 0; lines[n].p = (P); lines[n].len = (LEN); lines[n].set = (SET); n++; } while (0)
    /* A key line is kept as the key's struct (written as key=value at the end). */
#define INSERT_MISSING( SEC ) \
    for (j = 0; j < changes[SEC].count; j++) \
        if (!done[SEC][j]) \
        { \
            uint32_t at = n, k; \
            while (at && !lines[at - 1].set && (bs = lines[at - 1].p, blen = lines[at - 1].len, ini_strip( &bs, &blen ), !blen)) at--; \
            if (n >= INI_MAX_LINES) return 0; \
            for (k = n; k > at; k--) lines[k] = lines[k - 1]; \
            lines[at].p = 0; lines[at].len = 0; lines[at].set = &changes[SEC].keys[j]; n++; \
            done[SEC][j] = 1; \
        }

    for (start = 0; start <= size;)
    {
        uint32_t len = 0, next;
        const struct ini_key *set = 0;

        while (start + len < size && !(in[start + len] == '\n' && (eol_len == 1 || (len && in[start + len - 1] == '\r')))) len++;
        if (start + len < size)
        {
            next = start + len + 1;
            if (eol_len == 2) len--;
        }
        else next = size + 1;

        s = in + start; slen = len;
        ini_strip( &s, &slen );
        if (slen >= 2 && s[0] == '[' && s[slen - 1] == ']')
        {
            int found;
            if (section >= 0) INSERT_MISSING( section );
            found = ini_find( changes, count, s + 1, slen - 2 );
            if (found >= 0) seen[found] = 1;
            section = found;
            set = &header;   /* never blank, never a key */
        }
        else if (section >= 0)
        {
            for (i = 0; i < len && in[start + i] != '='; i++) ;
            if (i < len)
            {
                const uint8_t *k = in + start;
                uint32_t klen = i;
                ini_strip( &k, &klen );
                for (j = 0; j < changes[section].count; j++)
                    if (ini_same( k, klen, changes[section].keys[j].key, 1 ))
                    {
                        set = &changes[section].keys[j];
                        done[section][j] = 1;
                    }
            }
        }
        ADD_LINE( in + start, len, set == &header ? 0 : set );
        start = next;
    }
    if (section >= 0)
        for (j = 0; j < changes[section].count; j++)
            if (!done[section][j]) { ADD_LINE( 0, 0, &changes[section].keys[j] ); done[section][j] = 1; }
    for (i = 0; i < count; i++)
    {
        if (seen[i]) continue;
        while (n && !lines[n - 1].set && (bs = lines[n - 1].p, blen = lines[n - 1].len, ini_strip( &bs, &blen ), !blen)) n--;
        ADD_LINE( (const uint8_t *)"", 0, 0 );
        ADD_LINE( (const uint8_t *)changes[i].name, ini_str_len( changes[i].name ), &blank );
        for (j = 0; j < changes[i].count; j++) ADD_LINE( 0, 0, &changes[i].keys[j] );
        ADD_LINE( (const uint8_t *)"", 0, 0 );
    }
#undef ADD_LINE
#undef INSERT_MISSING

    for (i = 0; i < n; i++)
    {
        uint32_t need;
        if (i)
        {
            if (pos + eol_len > cap) return 0;
            if (eol_len == 2) out[pos++] = '\r';
            out[pos++] = '\n';
        }
        if (lines[i].set == &blank)            /* an added section's header */
        {
            need = lines[i].len + 2;
            if (pos + need > cap) return 0;
            out[pos++] = '[';
            put_bytes( out + pos, lines[i].p, lines[i].len ); pos += lines[i].len;
            out[pos++] = ']';
        }
        else if (lines[i].set)
        {
            uint32_t kl = ini_str_len( lines[i].set->key ), vl = ini_str_len( lines[i].set->value );
            if (pos + kl + 1 + vl > cap) return 0;
            put_bytes( out + pos, lines[i].set->key, kl ); pos += kl;
            out[pos++] = '=';
            put_bytes( out + pos, lines[i].set->value, vl ); pos += vl;
        }
        else
        {
            if (pos + lines[i].len > cap) return 0;
            put_bytes( out + pos, lines[i].p, lines[i].len ); pos += lines[i].len;
        }
    }
    return pos;
}

/* What the pack sets (make_pack.py INI, MOD_INI and USER). */
static const struct ini_key deusex_ini_firstrun[] = { { "FirstRun", "1100" } };
/* real fullscreen: DXVK applies the game's gamma ramp (its brightness) only there */
static const struct ini_key deusex_ini_deusexe[] =
    { { "RawInput", "False" }, { "FPSLimit", "60" }, { "BorderlessFullscreenWindow", "False" } };
static const struct ini_key deusex_ini_engine[] = { { "GameRenderDevice", "D3D9Drv.D3D9RenderDevice" } };
/* 960x540, which Wine-NX emulates and stretches to the 1280x720 screen: the interface
 * (whole multiples of 640x480 only) comes out a third larger, and every screen fits */
static const struct ini_key deusex_ini_client[] =
{
    { "FullscreenViewportX", "960" }, { "FullscreenViewportY", "540" },
    { "WindowedViewportX", "1280" }, { "WindowedViewportY", "720" },
    { "FullscreenColorBits", "32" }, { "WindowedColorBits", "32" },
    { "StartupFullscreen", "True" },
};
static const struct ini_key deusex_ini_buttons[] = { { "a", "Joy2" }, { "b", "Joy1" }, { "x", "Joy4" }, { "y", "Joy3" } };
static const struct ini_section deusex_ini[] =
{
    { "FirstRun", deusex_ini_firstrun, 1 },
    { "DeusExe", deusex_ini_deusexe, 3 },
    { "Engine.Engine", deusex_ini_engine, 1 },
    { "WinDrv.WindowsClient", deusex_ini_client, 7 },
    { "DXController.GamepadButtonMap", deusex_ini_buttons, 4 },
};
static const struct ini_key user_ini_input[] = { { "PageUp", "PrevBeltItem" }, { "Home", "NextBeltItem" } };
static const struct ini_section user_ini[] = { { "Engine.Input", user_ini_input, 2 } };
