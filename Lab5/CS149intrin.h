#ifndef CS149INTRIN_H_
#define CS149INTRIN_H_

#ifndef VECTOR_WIDTH
#define VECTOR_WIDTH 4
#endif

#include <cstdlib>
#include <cmath>
#include "logger.h"

extern Logger CS149Logger;

template <typename T>
struct __cs149_vec {
    T value[VECTOR_WIDTH];
};

struct __cs149_mask : __cs149_vec<bool> {};
#define __cs149_vec_float __cs149_vec<float>
#define __cs149_vec_int   __cs149_vec<int>

__cs149_mask _cs149_init_ones(int first = VECTOR_WIDTH);
__cs149_mask _cs149_mask_not(__cs149_mask& mask);
__cs149_mask _cs149_mask_or(__cs149_mask& a, __cs149_mask& b);
__cs149_mask _cs149_mask_and(__cs149_mask& a, __cs149_mask& b);
int _cs149_cntbits(__cs149_mask& mask);

void _cs149_vset_float(__cs149_vec_float& result, float value, __cs149_mask& mask);
void _cs149_vset_int(__cs149_vec_int& result, int value, __cs149_mask& mask);
__cs149_vec_float _cs149_vset_float(float value);
__cs149_vec_int _cs149_vset_int(int value);

void _cs149_vmove_float(__cs149_vec_float& dest, __cs149_vec_float& src, __cs149_mask& mask);
void _cs149_vmove_int(__cs149_vec_int& dest, __cs149_vec_int& src, __cs149_mask& mask);
void _cs149_vload_float(__cs149_vec_float& dest, float* src, __cs149_mask& mask);
void _cs149_vload_int(__cs149_vec_int& dest, int* src, __cs149_mask& mask);
void _cs149_vstore_float(float* dest, __cs149_vec_float& src, __cs149_mask& mask);
void _cs149_vstore_int(int* dest, __cs149_vec_int& src, __cs149_mask& mask);

void _cs149_vadd_float(__cs149_vec_float& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vadd_int(__cs149_vec_int& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_vsub_float(__cs149_vec_float& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vsub_int(__cs149_vec_int& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_vmult_float(__cs149_vec_float& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vmult_int(__cs149_vec_int& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_vdiv_float(__cs149_vec_float& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vdiv_int(__cs149_vec_int& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_vabs_float(__cs149_vec_float& result, __cs149_vec_float& a, __cs149_mask& mask);
void _cs149_vabs_int(__cs149_vec_int& result, __cs149_vec_int& a, __cs149_mask& mask);
void _cs149_vgt_float(__cs149_mask& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vgt_int(__cs149_mask& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_vlt_float(__cs149_mask& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_vlt_int(__cs149_mask& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_veq_float(__cs149_mask& result, __cs149_vec_float& a, __cs149_vec_float& b, __cs149_mask& mask);
void _cs149_veq_int(__cs149_mask& result, __cs149_vec_int& a, __cs149_vec_int& b, __cs149_mask& mask);
void _cs149_hadd_float(__cs149_vec_float& result, __cs149_vec_float& value);
void _cs149_interleave_float(__cs149_vec_float& result, __cs149_vec_float& value);
void addUserLog(const char* logStr);

#endif
