#include "CS149intrin.h"
#include <algorithm>
#include <cmath>

__cs149_mask _cs149_init_ones(int first) {
    __cs149_mask result{};
    for (int i = 0; i < VECTOR_WIDTH; ++i) result.value[i] = (i < first);
    return result;
}

__cs149_mask _cs149_mask_not(__cs149_mask& a) {
    __cs149_mask result{};
    for (int i = 0; i < VECTOR_WIDTH; ++i) result.value[i] = !a.value[i];
    CS149Logger.addLog("masknot", _cs149_init_ones(), VECTOR_WIDTH);
    return result;
}
__cs149_mask _cs149_mask_or(__cs149_mask& a, __cs149_mask& b) {
    __cs149_mask result{};
    for (int i = 0; i < VECTOR_WIDTH; ++i) result.value[i] = a.value[i] || b.value[i];
    CS149Logger.addLog("maskor", _cs149_init_ones(), VECTOR_WIDTH);
    return result;
}
__cs149_mask _cs149_mask_and(__cs149_mask& a, __cs149_mask& b) {
    __cs149_mask result{};
    for (int i = 0; i < VECTOR_WIDTH; ++i) result.value[i] = a.value[i] && b.value[i];
    CS149Logger.addLog("maskand", _cs149_init_ones(), VECTOR_WIDTH);
    return result;
}
int _cs149_cntbits(__cs149_mask& mask) {
    int count = 0;
    for (int i = 0; i < VECTOR_WIDTH; ++i) count += mask.value[i] ? 1 : 0;
    CS149Logger.addLog("cntbits", _cs149_init_ones(), VECTOR_WIDTH);
    return count;
}

template <typename T>
static void vset(__cs149_vec<T>& result, T value, __cs149_mask& mask) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) result.value[i] = value;
    CS149Logger.addLog("vset", mask, VECTOR_WIDTH);
}
void _cs149_vset_float(__cs149_vec_float& result, float value, __cs149_mask& mask) { vset(result, value, mask); }
void _cs149_vset_int(__cs149_vec_int& result, int value, __cs149_mask& mask) { vset(result, value, mask); }
__cs149_vec_float _cs149_vset_float(float value) {
    __cs149_vec_float result{}; __cs149_mask all = _cs149_init_ones(); _cs149_vset_float(result, value, all); return result;
}
__cs149_vec_int _cs149_vset_int(int value) {
    __cs149_vec_int result{}; __cs149_mask all = _cs149_init_ones(); _cs149_vset_int(result, value, all); return result;
}

template <typename T>
static void vmove(__cs149_vec<T>& dest, __cs149_vec<T>& src, __cs149_mask& mask) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) dest.value[i] = src.value[i];
    CS149Logger.addLog("vmove", mask, VECTOR_WIDTH);
}
void _cs149_vmove_float(__cs149_vec_float& d, __cs149_vec_float& s, __cs149_mask& m) { vmove(d, s, m); }
void _cs149_vmove_int(__cs149_vec_int& d, __cs149_vec_int& s, __cs149_mask& m) { vmove(d, s, m); }

template <typename T>
static void vload(__cs149_vec<T>& dest, T* src, __cs149_mask& mask) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) dest.value[i] = src[i];
    CS149Logger.addLog("vload", mask, VECTOR_WIDTH);
}
void _cs149_vload_float(__cs149_vec_float& d, float* s, __cs149_mask& m) { vload(d, s, m); }
void _cs149_vload_int(__cs149_vec_int& d, int* s, __cs149_mask& m) { vload(d, s, m); }

template <typename T>
static void vstore(T* dest, __cs149_vec<T>& src, __cs149_mask& mask) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) dest[i] = src.value[i];
    CS149Logger.addLog("vstore", mask, VECTOR_WIDTH);
}
void _cs149_vstore_float(float* d, __cs149_vec_float& s, __cs149_mask& m) { vstore(d, s, m); }
void _cs149_vstore_int(int* d, __cs149_vec_int& s, __cs149_mask& m) { vstore(d, s, m); }

template <typename T, typename Op>
static void binaryOp(__cs149_vec<T>& result, __cs149_vec<T>& a, __cs149_vec<T>& b, __cs149_mask& mask, Op op, const char* name) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) result.value[i] = op(a.value[i], b.value[i]);
    CS149Logger.addLog(name, mask, VECTOR_WIDTH);
}
#define DEFINE_BINARY(NAME, TYPE, OP, LABEL) \
void NAME(__cs149_vec<TYPE>& r, __cs149_vec<TYPE>& a, __cs149_vec<TYPE>& b, __cs149_mask& m) { \
    binaryOp(r, a, b, m, [](TYPE x, TYPE y) { return x OP y; }, LABEL); \
}
DEFINE_BINARY(_cs149_vadd_float, float, +, "vadd")
DEFINE_BINARY(_cs149_vadd_int, int, +, "vadd")
DEFINE_BINARY(_cs149_vsub_float, float, -, "vsub")
DEFINE_BINARY(_cs149_vsub_int, int, -, "vsub")
DEFINE_BINARY(_cs149_vmult_float, float, *, "vmult")
DEFINE_BINARY(_cs149_vmult_int, int, *, "vmult")
DEFINE_BINARY(_cs149_vdiv_float, float, /, "vdiv")
DEFINE_BINARY(_cs149_vdiv_int, int, /, "vdiv")
#undef DEFINE_BINARY

template <typename T>
static void vabs(__cs149_vec<T>& result, __cs149_vec<T>& a, __cs149_mask& mask, const char* name) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) result.value[i] = static_cast<T>(std::abs(a.value[i]));
    CS149Logger.addLog(name, mask, VECTOR_WIDTH);
}
void _cs149_vabs_float(__cs149_vec_float& r, __cs149_vec_float& a, __cs149_mask& m) { vabs(r, a, m, "vabs"); }
void _cs149_vabs_int(__cs149_vec_int& r, __cs149_vec_int& a, __cs149_mask& m) { vabs(r, a, m, "vabs"); }

template <typename T, typename Compare>
static void compareOp(__cs149_mask& result, __cs149_vec<T>& a, __cs149_vec<T>& b, __cs149_mask& mask, Compare cmp, const char* name) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) if (mask.value[i]) result.value[i] = cmp(a.value[i], b.value[i]);
    CS149Logger.addLog(name, mask, VECTOR_WIDTH);
}
#define DEFINE_COMPARE(NAME, TYPE, OP, LABEL) \
void NAME(__cs149_mask& r, __cs149_vec<TYPE>& a, __cs149_vec<TYPE>& b, __cs149_mask& m) { \
    compareOp(r, a, b, m, [](TYPE x, TYPE y) { return x OP y; }, LABEL); \
}
DEFINE_COMPARE(_cs149_vgt_float, float, >, "vgt")
DEFINE_COMPARE(_cs149_vgt_int, int, >, "vgt")
DEFINE_COMPARE(_cs149_vlt_float, float, <, "vlt")
DEFINE_COMPARE(_cs149_vlt_int, int, <, "vlt")
DEFINE_COMPARE(_cs149_veq_float, float, ==, "veq")
DEFINE_COMPARE(_cs149_veq_int, int, ==, "veq")
#undef DEFINE_COMPARE

void _cs149_hadd_float(__cs149_vec_float& result, __cs149_vec_float& value) {
    for (int i = 0; i < VECTOR_WIDTH / 2; ++i) {
        const float pairSum = value.value[2 * i] + value.value[2 * i + 1];
        result.value[2 * i] = pairSum;
        result.value[2 * i + 1] = pairSum;
    }
}
void _cs149_interleave_float(__cs149_vec_float& result, __cs149_vec_float& value) {
    for (int i = 0; i < VECTOR_WIDTH; ++i) {
        const int index = i < VECTOR_WIDTH / 2
            ? 2 * i
            : 2 * (i - VECTOR_WIDTH / 2) + 1;
        result.value[i] = value.value[index];
    }
}
void addUserLog(const char* logStr) {
    CS149Logger.addLog(logStr, _cs149_init_ones(), 0);
}
