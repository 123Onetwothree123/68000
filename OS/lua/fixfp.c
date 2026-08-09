/* fixfp.c —— 软浮点乘除替换实现（68000 模拟器移植 workaround）
 *
 * 背景：该模拟器的 ADD/ADDQ/SUB 系指令只更新 C 标志、不更新 X 标志
 *（实测：add.l/addq.l/sub.l 溢出/借位后 addx.l/subx.l/rox r 读到的 X 恒为 0）。
 * libgcc 的 __muldf3/__divdf3/__mulsf3 等用 addl+addxl 进位链做多字运算，
 * 在 X 恒 0 时全部算错（如 2.0*3.0=0、10.0/2.0=极小值、strtod/strtof 失效、
 * printf %lld 恒打印 0）。
 *
 * 本文件用纯 32 位运算 + 显式比较进位（add.l+cmp，不依赖 X 标志）重写
 * __mulsf3/__divsf3/__muldf3/__divdf3，链接时优先于 libgcc 归档成员被选中。
 * 加法/减法（__adddf3 等）实测正常，仍用 libgcc 原版。
 *
 * 舍入：guard+sticky 的 round-to-nearest-even；denormal 下溢直接截断
 *（对 REPL 演示精度足够）。已在主机上用随机数与原生乘除做过对拍验证。
 */
typedef unsigned int u32;
typedef int s32;

typedef union { float f; u32 u; } F32;
typedef union { double d; u32 u[2]; } F64;

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define DH 1                            /* double 高 32 位在 u[1]（主机对拍用） */
#define DL 0
#else
#define DH 0                            /* m68k 大端：高 32 位在 u[0] */
#define DL 1
#endif

/* --- 进位安全原语（不依赖 X 标志） --- */
/* 取最高位：GCC 会把任何形式的 (x>>31)/(x<0)?1:0 编成 add+subx+neg 惯用法，
 * 而模拟器 ADD/SUB 不更新 X 标志，该惯用法恒得 0 —— 必须用 btst 绕开 */
static u32 topbit(u32 x)
{
#if defined(__m68k__)
    u32 r;
    __asm__("moveq #0,%0\n\t"
            "btst #31,%1\n\t"
            "sne %0\n\t"
            "negb %0"
            : "=&d"(r)
            : "d"(x));
    return r;
#else
    return x >> 31;             /* 主机对拍用 */
#endif
}
static u32 addc(u32 a, u32 b, u32 *sum) /* *sum=a+b，返回进位 */
{
    u32 s = a + b;
    *sum = s;
    return s < a;
}
/* a*b 的 64 位积 -> *hi:*lo，全部走 16x16->32 的 mulu 与显式进位 */
static void mult32(u32 a, u32 b, u32 *hi, u32 *lo)
{
    u32 a0 = a & 0xFFFFu, a1 = a >> 16;
    u32 b0 = b & 0xFFFFu, b1 = b >> 16;
    u32 p0 = a0 * b0;               /* < 2^32，精确 */
    u32 p1 = a0 * b1;
    u32 p2 = a1 * b0;
    u32 p3 = a1 * b1;
    u32 mid, t;
    u32 c1 = addc(p1, p2, &mid);    /* p1+p2 可能溢出 32 位 */
    u32 c2 = addc(p0, mid << 16, &t);
    *lo = t;
    *hi = p3 + (mid >> 16) + c2 + (c1 << 16);
}

/* ================= float（binary32） ================= */

/* 解包：返回无偏指数，*m 带隐含的 1（denormal 左规）；调用者保证非 0/inf/nan */
static int f32_unpack(u32 u, u32 *m)
{
    int e = (int)((u >> 23) & 0xFF);
    u32 mant = u & 0x7FFFFFu;
    if (e == 0)                     /* denormal：规格化 */
    {
        int ue = -126;
        while ((mant & 0x800000u) == 0)
        {
            mant <<= 1;
            --ue;
        }
        *m = mant;
        return ue;
    }
    *m = mant | 0x800000u;
    return e - 127;
}

/* 组装：e 为已加偏指数，m24 带隐含前导 1 */
static float f32_pack(u32 sign, int e, u32 m24, u32 guard, u32 sticky)
{
    F32 r;
    if (guard && (sticky || (m24 & 1u)))    /* round to nearest even */
    {
        ++m24;
        if (m24 >> 24)              /* 尾数进位溢出：右规，指数 +1 */
        {
            m24 >>= 1;
            ++e;
        }
    }
    if (e >= 0xFF)                  /* 上溢 -> inf */
    {
        r.u = sign | 0x7F800000u;
        return r.f;
    }
    if (e <= 0)                     /* 下溢 -> denormal（截断）或零 */
    {
        if (e < -23)
        {
            r.u = sign;
            return r.f;
        }
        m24 >>= (1 - e);
        r.u = sign | m24;
        return r.f;
    }
    r.u = sign | ((u32)e << 23) | (m24 & 0x7FFFFFu);
    return r.f;
}

float __mulsf3(float fa, float fb)
{
    F32 a, b, r;
    a.f = fa;
    b.f = fb;
    u32 sign = (a.u ^ b.u) & 0x80000000u;
    u32 ea = (a.u >> 23) & 0xFF, eb = (b.u >> 23) & 0xFF;
    u32 ma = a.u & 0x7FFFFFu, mb = b.u & 0x7FFFFFu;
    if (ea == 0xFF)                         /* a 是 inf/nan */
    {
        if (ma) { return fa; }
        if (eb == 0 && mb == 0) { r.u = 0x7FC00000u; return r.f; } /* inf*0=nan */
        r.u = sign | 0x7F800000u;
        return r.f;
    }
    if (eb == 0xFF)                         /* b 是 inf/nan */
    {
        if (mb) { return fb; }
        if (ea == 0 && ma == 0) { r.u = 0x7FC00000u; return r.f; }
        r.u = sign | 0x7F800000u;
        return r.f;
    }
    if ((ea == 0 && ma == 0) || (eb == 0 && mb == 0))     /* 有零 */
    {
        r.u = sign;
        return r.f;
    }
    int e = f32_unpack(a.u, &ma) + f32_unpack(b.u, &mb);
    u32 hi, lo;
    mult32(ma, mb, &hi, &lo);       /* 48 位积：hi = bits[47:32]，lo = bits[31:0] */
    if (hi & 0x8000u)               /* 前导 1 在 bit47：指数 +1 */
    {
        ++e;
    }
    else                            /* 前导 1 在 bit46：左规一位 */
    {
        hi = (hi << 1) | topbit(lo);
        lo <<= 1;
    }
    u32 m24 = ((hi & 0xFFFFu) << 8) | (lo >> 24);   /* 尾数 = bits[47:24] */
    u32 guard = (lo >> 23) & 1u;
    u32 sticky = lo & 0x7FFFFFu;
    return f32_pack(sign, e + 127, m24, guard, sticky);
}

float __divsf3(float fa, float fb)
{
    F32 a, b, r;
    a.f = fa;
    b.f = fb;
    u32 sign = (a.u ^ b.u) & 0x80000000u;
    u32 ea = (a.u >> 23) & 0xFF, eb = (b.u >> 23) & 0xFF;
    u32 ma = a.u & 0x7FFFFFu, mb = b.u & 0x7FFFFFu;
    if (ea == 0xFF)                         /* a inf/nan */
    {
        if (ma) { return fa; }
        if (eb == 0xFF) { r.u = 0x7FC00000u; return r.f; }  /* inf/inf=nan */
        r.u = sign | 0x7F800000u;
        return r.f;
    }
    if (eb == 0xFF)                         /* b inf/nan */
    {
        if (mb) { return fb; }
        r.u = sign;                                         /* x/inf=0 */
        return r.f;
    }
    if (eb == 0 && mb == 0)                 /* 除零 */
    {
        if (ea == 0 && ma == 0) { r.u = 0x7FC00000u; return r.f; } /* 0/0=nan */
        r.u = sign | 0x7F800000u;
        return r.f;
    }
    if (ea == 0 && ma == 0)                 /* 0/x=0 */
    {
        r.u = sign;
        return r.f;
    }
    int e = f32_unpack(a.u, &ma) - f32_unpack(b.u, &mb);
    if (ma < mb)                    /* 保证商在 [1,2)：被除数先抬一位 */
    {
        ma <<= 1;
        --e;
    }
    /* 商的整数位恒为 1（ma >= mb 且 ma < 2*mb），余数 = ma - mb < mb */
    u32 rem = ma - mb;
    /* 再逐位长除 25 位小数：q = floor(rem * 2^25 / mb) */
    u32 q = 0;
    for (int i = 0; i < 25; ++i)
    {
        u32 r2 = rem << 1;          /* rem < mb <= 2^24，r2 < 2^25 不溢出 */
        q <<= 1;
        if (r2 >= mb)
        {
            rem = r2 - mb;
            q |= 1u;
        }
        else
        {
            rem = r2;
        }
    }
    /* 完整商 = (1 << 25) | q，前导 1 在 bit25 */
    u32 m24 = (1u << 23) | (q >> 2);        /* 尾数 = bits[25:2]，含前导 1 */
    u32 guard = (q >> 1) & 1u;
    u32 sticky = (q & 1u) | (rem ? 1u : 0u);
    return f32_pack(sign, e + 127, m24, guard, sticky);
}

/* ================= double（binary64） ================= */

/* 解包 double：尾数 53 位 -> mh(高 21 位含隐含 1):ml(低 32 位)；调用者保证非 0/inf/nan */
static int f64_unpack(u32 uh, u32 ul, u32 *mh, u32 *ml)
{
    int e = (int)((uh >> 20) & 0x7FF);
    u32 h = uh & 0xFFFFFu;
    if (e == 0)                     /* denormal：左规到 bit52 */
    {
        int ue = -1022;
        while ((h & 0x100000u) == 0)
        {
            h = (h << 1) | topbit(ul);
            ul <<= 1;
            --ue;
        }
        *mh = h;
        *ml = ul;
        return ue;
    }
    *mh = h | 0x100000u;
    *ml = ul;
    return e - 1023;
}

/* 组装：e 为已加偏指数，mh:ml 为 53 位尾数（含前导 1） */
static double f64_pack(u32 sign, int e, u32 mh, u32 ml, u32 guard, u32 sticky)
{
    F64 r;
    if (guard && (sticky || (ml & 1u)))     /* round to nearest even */
    {
        u32 c = addc(ml, 1u, &ml);
        mh += c;                    /* mh <= 2^21，加进位不会溢出 32 位 */
        if (mh >> 21)               /* 尾数溢出：右规，指数 +1 */
        {
            ml = (mh << 31) | (ml >> 1);
            mh >>= 1;
            ++e;
        }
    }
    if (e >= 0x7FF)                 /* 上溢 -> inf */
    {
        r.u[DH] = sign | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if (e <= 0)                     /* 下溢 -> denormal（截断）或零 */
    {
        int sh;
        if (e < -52)
        {
            r.u[DH] = sign;
            r.u[DL] = 0;
            return r.d;
        }
        sh = 1 - e;                 /* 右移成 denormal */
        while (sh-- > 0)
        {
            ml = (mh << 31) | (ml >> 1);
            mh >>= 1;
        }
        r.u[DH] = sign | mh;
        r.u[DL] = ml;
        return r.d;
    }
    r.u[DH] = sign | ((u32)e << 20) | (mh & 0xFFFFFu);
    r.u[DL] = ml;
    return r.d;
}

double __muldf3(double da, double db)
{
    F64 a, b, r;
    a.d = da;
    b.d = db;
    u32 sign = (a.u[DH] ^ b.u[DH]) & 0x80000000u;
    u32 ea = (a.u[DH] >> 20) & 0x7FF, eb = (b.u[DH] >> 20) & 0x7FF;
    u32 ha = a.u[DH] & 0xFFFFFu, hb = b.u[DH] & 0xFFFFFu;
    if (ea == 0x7FF)                        /* a inf/nan */
    {
        if (ha || a.u[DL]) { return da; }
        if (eb == 0 && hb == 0 && b.u[DL] == 0) { r.u[DH] = 0x7FF80000u; r.u[DL] = 0; return r.d; }
        r.u[DH] = sign | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if (eb == 0x7FF)                        /* b inf/nan */
    {
        if (hb || b.u[DL]) { return db; }
        if (ea == 0 && ha == 0 && a.u[DL] == 0) { r.u[DH] = 0x7FF80000u; r.u[DL] = 0; return r.d; }
        r.u[DH] = sign | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if ((ea == 0 && ha == 0 && a.u[DL] == 0) || (eb == 0 && hb == 0 && b.u[DL] == 0))
    {
        r.u[DH] = sign;                     /* 有零 */
        r.u[DL] = 0;
        return r.d;
    }
    u32 ah, al, bh, bl;
    int e = f64_unpack(a.u[DH], a.u[DL], &ah, &al) + f64_unpack(b.u[DH], b.u[DL], &bh, &bl);
    /* (ah:al)*(bh:bl)，106 位积，累加进 p3:p2:p1:p0 */
    u32 p0, p1, p2, p3, hi, lo, c, c2;
    mult32(al, bl, &hi, &lo);               /* 位置 0 */
    p0 = lo;
    p1 = hi;
    mult32(ah, bl, &hi, &lo);               /* 位置 32（积 < 2^53，hi < 2^21） */
    c = addc(p1, lo, &p1);
    p2 = hi + c;
    p3 = 0;
    mult32(al, bh, &hi, &lo);               /* 位置 32 */
    c = addc(p1, lo, &p1);
    c2 = addc(p2, hi, &p2);
    p3 += c2;
    c = addc(p2, c, &p2);                   /* p1 的进位落到 p2 */
    p3 += c;
    mult32(ah, bh, &hi, &lo);               /* 位置 64（ah,bh <= 2^21，积 < 2^42） */
    c = addc(p2, lo, &p2);
    p3 += hi + c;
    /* 积在 [2^104, 2^106)：p3 = bits[127:96]，前导 1 在 bit104 或 bit105(p3 bit9) */
    u32 dropped = 0;
    if (p3 & 0x200u)                        /* bit105：右规一位，指数 +1 */
    {
        ++e;
        dropped = p0 & 1u;                  /* 被移出的位并入 sticky */
        p0 = (p1 << 31) | (p0 >> 1);
        p1 = (p2 << 31) | (p1 >> 1);
        p2 = (p3 << 31) | (p2 >> 1);
        p3 >>= 1;
    }
    /* 前导 1 在 bit104；尾数 53 位 = bits[104:52] */
    u32 mh = ((p3 & 0x1FFu) << 12) | (p2 >> 20);    /* bits[104:84] */
    u32 ml = (p2 << 12) | (p1 >> 20);               /* bits[83:52] */
    u32 guard = (p1 >> 19) & 1u;                    /* bit51 */
    u32 sticky = (p1 & 0x7FFFFu) | (p0 ? 1u : 0u) | dropped;
    return f64_pack(sign, e + 1023, mh, ml, guard, sticky);
}

double __divdf3(double da, double db)
{
    F64 a, b, r;
    a.d = da;
    b.d = db;
    u32 sign = (a.u[DH] ^ b.u[DH]) & 0x80000000u;
    u32 ea = (a.u[DH] >> 20) & 0x7FF, eb = (b.u[DH] >> 20) & 0x7FF;
    u32 ha = a.u[DH] & 0xFFFFFu, hb = b.u[DH] & 0xFFFFFu;
    if (ea == 0x7FF)                        /* a inf/nan */
    {
        if (ha || a.u[DL]) { return da; }
        if (eb == 0x7FF) { r.u[DH] = 0x7FF80000u; r.u[DL] = 0; return r.d; }
        r.u[DH] = sign | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if (eb == 0x7FF)                        /* b inf/nan */
    {
        if (hb || b.u[DL]) { return db; }
        r.u[DH] = sign;                     /* x/inf=0 */
        r.u[DL] = 0;
        return r.d;
    }
    if (eb == 0 && hb == 0 && b.u[DL] == 0) /* 除零 */
    {
        if (ea == 0 && ha == 0 && a.u[DL] == 0) { r.u[DH] = 0x7FF80000u; r.u[DL] = 0; return r.d; }
        r.u[DH] = sign | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if (ea == 0 && ha == 0 && a.u[DL] == 0) /* 0/x=0 */
    {
        r.u[DH] = sign;
        r.u[DL] = 0;
        return r.d;
    }
    u32 ah, al, bh, bl;
    int e = f64_unpack(a.u[DH], a.u[DL], &ah, &al) - f64_unpack(b.u[DH], b.u[DL], &bh, &bl);
    /* 保证被除数 >= 除数，使商 ∈ [1,2) */
    if (ah < bh || (ah == bh && al < bl))
    {
        ah = (ah << 1) | topbit(al);        /* ah <= 2^21，左移不溢出 */
        al <<= 1;
        --e;
    }
    /* 商的整数位恒为 1，余数 = ma - mb（< mb） */
    u32 borrow0 = al < bl ? 1u : 0u;
    u32 rh = ah - bh - borrow0;
    u32 rl = al - bl;
    /* 再逐位长除 54 位小数：q = floor(rem * 2^54 / mb)，54 位 */
    u32 qh = 0, ql = 0;
    for (int i = 0; i < 54; ++i)
    {
        u32 rh2 = (rh << 1) | topbit(rl);   /* 余数 *2（rh < mb <= 2^53） */
        u32 rl2 = rl << 1;
        u32 qh2 = (qh << 1) | topbit(ql);   /* 商 64 位左移（qh 高 ql 低） */
        ql <<= 1;
        qh = qh2;
        if (rh2 > bh || (rh2 == bh && rl2 >= bl))
        {
            u32 borrow = rl2 < bl ? 1u : 0u;
            rl = rl2 - bl;
            rh = rh2 - bh - borrow;
            ql |= 1u;
        }
        else
        {
            rh = rh2;
            rl = rl2;
        }
    }
    /* 完整商 = (1 << 54) | q，前导 1 在 bit54；尾数 = bits[54:2] */
    qh |= 1u << 22;                         /* 整数位放到 bit54（qh = bits[63:32]） */
    u32 mh = (qh >> 2) & 0x1FFFFFu;         /* bits[54:34] */
    u32 ml = (qh << 30) | (ql >> 2);        /* bits[33:2] */
    u32 guard = (ql >> 1) & 1u;
    u32 sticky = (ql & 1u) | ((rh || rl) ? 1u : 0u);
    return f64_pack(sign, e + 1023, mh, ml, guard, sticky);
}

/* ================= 加减（进位安全） =================
 * 工作刻度：尾数左移 2 位（bit1=guard, bit0=sticky），指数对齐到较大者。
 */

/* float：m24 右移 d 位，返回 (m>>d)<<2 | guard<<1 | sticky */
static u32 f32_align(u32 m, int d)
{
    u32 res, g, s;
    if (d == 0 || m == 0)
    {
        return m << 2;
    }
    if (d > 25)                     /* m < 2^24：d>=25 时 res=0、guard=0、sticky=1 */
    {
        d = 25;
    }
    res = m >> d;
    g = (m >> (d - 1)) & 1u;
    s = (d >= 2 && (m & ((1u << (d - 1)) - 1u))) ? 1u : 0u;
    return (res << 2) | (g << 1) | s;
}

static float f32_addsub(float fa, float fb, int isub)
{
    F32 a, b, r;
    a.f = fa;
    b.f = fb;
    u32 sa = topbit(a.u);
    u32 sb = topbit(b.u) ^ (u32)isub;       /* b 的有效符号 */
    u32 ea = (a.u >> 23) & 0xFF, eb = (b.u >> 23) & 0xFF;
    u32 ma0 = a.u & 0x7FFFFFu, mb0 = b.u & 0x7FFFFFu;
    if (ea == 0xFF && ma0) { return fa; }           /* a nan */
    if (eb == 0xFF && mb0) { return fb; }           /* b nan */
    if (ea == 0xFF && eb == 0xFF)                   /* inf ± inf */
    {
        if (sa != sb) { r.u = 0x7FC00000u; return r.f; }
        r.u = (sa << 31) | 0x7F800000u;
        return r.f;
    }
    if (ea == 0xFF) { return fa; }                  /* a inf */
    if (eb == 0xFF) { r.u = (sb << 31) | 0x7F800000u; return r.f; }
    int azero = (ea == 0 && ma0 == 0);
    int bzero = (eb == 0 && mb0 == 0);
    if (azero && bzero) { r.u = (sa & sb) << 31; return r.f; }
    if (azero) { r.u = (sb << 31) | (eb << 23) | mb0; return r.f; }
    if (bzero) { return fa; }
    u32 ma, mb;
    int ua = f32_unpack(a.u, &ma), ub = f32_unpack(b.u, &mb);
    /* 对齐到较大指数 */
    int e;
    u32 am, bm;
    if (ua >= ub)
    {
        e = ua;
        am = f32_align(ma, 0);
        bm = f32_align(mb, ua - ub);
    }
    else
    {
        e = ub;
        am = f32_align(ma, ub - ua);
        bm = f32_align(mb, 0);
    }
    u32 sign, res;
    if (sa == sb)                           /* 同号相加 */
    {
        sign = sa << 31;
        res = am + bm;                      /* <= 2^27-2，bit26 为进位 */
        if (res & 0x4000000u)
        {
            /* 右规：guard'=bit2，sticky'=bit1|bit0（保留 RNE 所需的 half 信息） */
            res = ((res >> 1) & ~1u) | ((res & 3u) ? 1u : 0u);
            ++e;
        }
    }
    else                                    /* 异号相减（大减小） */
    {
        if (am == bm) { r.u = 0; return r.f; }      /* 完全抵消 -> +0 */
        if (am > bm) { sign = sa << 31; res = am - bm; }
        else         { sign = sb << 31; res = bm - am; }
        while ((res & 0x2000000u) == 0)             /* 左规到 bit25 */
        {
            res <<= 1;
            --e;
        }
    }
    u32 m24 = res >> 2;
    u32 guard = (res >> 1) & 1u;
    u32 sticky = res & 1u;
    return f32_pack(sign, e + 127, m24, guard, sticky);
}

float __addsf3(float fa, float fb) { return f32_addsub(fa, fb, 0); }
float __subsf3(float fa, float fb) { return f32_addsub(fa, fb, 1); }
float __negsf2(float fa)
{
    F32 a;
    a.f = fa;
    a.u ^= 0x80000000u;
    return a.f;
}

/* double：m53 右移 d 位，返回 ((m>>d)<<2 | guard<<1 | sticky) 到 oh:ol（55 位） */
static void f64_align(u32 mh, u32 ml, int d, u32 *oh, u32 *ol)
{
    u32 h = mh, l = ml;
    u32 st = 0, g;
    if (d == 0 || (mh == 0 && ml == 0))
    {
        *oh = (mh << 2) | (ml >> 30);
        *ol = ml << 2;
        return;
    }
    /* 先折叠 d-1 位移出位到 sticky（最多 54 次循环） */
    while (d > 1 && (h != 0 || l != 0))
    {
        st |= l & 1u;
        l = (l >> 1) | (h << 31);
        h >>= 1;
        --d;
    }
    g = l & 1u;                     /* 最后一位是 guard */
    l = (l >> 1) | (h << 31);
    h >>= 1;
    *oh = (h << 2) | (l >> 30);
    *ol = (l << 2) | (g << 1) | st;
}

static double f64_addsub(double da, double db, int isub)
{
    F64 a, b, r;
    a.d = da;
    b.d = db;
    u32 sa = topbit(a.u[DH]);
    u32 sb = topbit(b.u[DH]) ^ (u32)isub;
    u32 ea = (a.u[DH] >> 20) & 0x7FF, eb = (b.u[DH] >> 20) & 0x7FF;
    u32 ha = a.u[DH] & 0xFFFFFu, hb = b.u[DH] & 0xFFFFFu;
    if (ea == 0x7FF && (ha || a.u[DL])) { return da; }          /* a nan */
    if (eb == 0x7FF && (hb || b.u[DL])) { return db; }          /* b nan */
    if (ea == 0x7FF && eb == 0x7FF)                             /* inf ± inf */
    {
        if (sa != sb) { r.u[DH] = 0x7FF80000u; r.u[DL] = 0; return r.d; }
        r.u[DH] = (sa << 31) | 0x7FF00000u;
        r.u[DL] = 0;
        return r.d;
    }
    if (ea == 0x7FF) { return da; }
    if (eb == 0x7FF) { r.u[DH] = (sb << 31) | 0x7FF00000u; r.u[DL] = 0; return r.d; }
    int azero = (ea == 0 && ha == 0 && a.u[DL] == 0);
    int bzero = (eb == 0 && hb == 0 && b.u[DL] == 0);
    if (azero && bzero) { r.u[DH] = (sa & sb) << 31; r.u[DL] = 0; return r.d; }
    if (azero) { r.u[DH] = (sb << 31) | (eb << 20) | hb; r.u[DL] = b.u[DL]; return r.d; }
    if (bzero) { return da; }
    u32 mah, mal, mbh, mbl;
    int ua = f64_unpack(a.u[DH], a.u[DL], &mah, &mal);
    int ub = f64_unpack(b.u[DH], b.u[DL], &mbh, &mbl);
    int e;
    u32 ah, al, bh, bl;
    if (ua >= ub)
    {
        e = ua;
        f64_align(mah, mal, 0, &ah, &al);
        f64_align(mbh, mbl, ua - ub, &bh, &bl);
    }
    else
    {
        e = ub;
        f64_align(mah, mal, ub - ua, &ah, &al);
        f64_align(mbh, mbl, 0, &bh, &bl);
    }
    u32 sign, rh, rl;
    if (sa == sb)                           /* 同号相加（55 位 + 1 进位位） */
    {
        u32 c;
        sign = sa << 31;
        c = addc(al, bl, &rl);
        rh = ah + bh + c;                   /* ah+bh <= 2^24，加进位不溢出 */
        if (rh & 0x800000u)                 /* bit55 进位：右规，保留 half 信息 */
        {
            rl = (((rl >> 1) | (rh << 31)) & ~1u) | ((rl & 3u) ? 1u : 0u);
            rh = (rh >> 1);
            ++e;
        }
    }
    else                                    /* 异号相减（大减小） */
    {
        if (ah == bh && al == bl) { r.u[DH] = 0; r.u[DL] = 0; return r.d; }
        u32 borrow;
        if (ah > bh || (ah == bh && al > bl))
        {
            sign = sa << 31;
            borrow = al < bl ? 1u : 0u;
            rl = al - bl;
            rh = ah - bh - borrow;
        }
        else
        {
            sign = sb << 31;
            borrow = bl < al ? 1u : 0u;
            rl = bl - al;
            rh = bh - ah - borrow;
        }
        while ((rh & 0x400000u) == 0)       /* 左规到 bit54（vh bit22） */
        {
            rh = (rh << 1) | topbit(rl);
            rl <<= 1;
            --e;
        }
    }
    /* 结果：m53 = rh:rl >> 2 */
    u32 mh = rh >> 2;
    u32 ml = (rl >> 2) | ((rh & 3u) << 30);
    u32 guard = (rl >> 1) & 1u;
    u32 sticky = rl & 1u;
    return f64_pack(sign, e + 1023, mh, ml, guard, sticky);
}

double __adddf3(double da, double db) { return f64_addsub(da, db, 0); }
double __subdf3(double da, double db) { return f64_addsub(da, db, 1); }
double __negdf2(double da)
{
    F64 a;
    a.d = da;
    a.u[DH] ^= 0x80000000u;
    return a.d;
}

/* ================= 比较（不用 X 标志） ================= */

static int f64_cmpmag(u32 ah, u32 al, u32 bh, u32 bl)
{
    if (ah != bh) { return ah < bh ? -1 : 1; }
    if (al != bl) { return al < bl ? -1 : 1; }
    return 0;
}

int __cmpdf2_internal(double da, double db, int nanres)
{
    F64 a, b;
    a.d = da;
    b.d = db;
    u32 amag = a.u[DH] & 0x7FFFFFFFu, bmag = b.u[DH] & 0x7FFFFFFFu;
    int nan_a = ((a.u[DH] & 0x7FF00000u) == 0x7FF00000u) && ((a.u[DH] & 0xFFFFFu) || a.u[DL]);
    int nan_b = ((b.u[DH] & 0x7FF00000u) == 0x7FF00000u) && ((b.u[DH] & 0xFFFFFu) || b.u[DL]);
    int sa, sb, c;
    if (nan_a || nan_b) { return nanres; }
    if (amag == 0 && a.u[DL] == 0)
    {
        if (bmag == 0 && b.u[DL] == 0) { return 0; }    /* ±0 == ±0 */
    }
    sa = (int)topbit(a.u[DH]);
    sb = (int)topbit(b.u[DH]);
    if (sa != sb) { return sa ? -1 : 1; }
    c = f64_cmpmag(amag, a.u[DL], bmag, b.u[DL]);
    return sa ? -c : c;
}
int __cmpdf2(double da, double db) { return __cmpdf2_internal(da, db, 1); }

int __cmpsf2_internal(float fa, float fb, int nanres)
{
    F32 a, b;
    a.f = fa;
    b.f = fb;
    u32 amag = a.u & 0x7FFFFFFFu, bmag = b.u & 0x7FFFFFFFu;
    int nan_a = ((a.u & 0x7F800000u) == 0x7F800000u) && (a.u & 0x7FFFFFu);
    int nan_b = ((b.u & 0x7F800000u) == 0x7F800000u) && (b.u & 0x7FFFFFu);
    int sa, sb, c;
    if (nan_a || nan_b) { return nanres; }
    if (amag == 0 && bmag == 0) { return 0; }           /* ±0 == ±0 */
    sa = (int)topbit(a.u);
    sb = (int)topbit(b.u);
    if (sa != sb) { return sa ? -1 : 1; }
    if (amag != bmag) { c = amag < bmag ? -1 : 1; }
    else { c = 0; }
    return sa ? -c : c;
}
int __cmpsf2(float fa, float fb) { return __cmpsf2_internal(fa, fb, 1); }
