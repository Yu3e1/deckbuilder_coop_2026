// Linux 上链接引擎时需要的一组数学函数别名。
//
// Cocos2d-x 4.0 自带的预编译物理库（external/chipmunk 的 .a 文件）是用旧版
// glibc 编译的，引用了 __powf_finite、__expf_finite 这一类符号。glibc 2.31
// 起不再提供它们，在新的发行版（例如 Ubuntu 22.04 / 24.04）上链接会报
// 「undefined reference to __powf_finite」。这里把这些名字转给标准的
// 数学函数，结果完全相同。
//
// 只在 Linux 上编译（见根目录 CMakeLists.txt），Windows 不需要。
#include <cmath>

extern "C" {

float __powf_finite(float x, float y) { return std::pow(x, y); }
float __expf_finite(float x) { return std::exp(x); }
float __logf_finite(float x) { return std::log(x); }
float __acosf_finite(float x) { return std::acos(x); }
float __asinf_finite(float x) { return std::asin(x); }
float __atan2f_finite(float y, float x) { return std::atan2(y, x); }
float __sqrtf_finite(float x) { return std::sqrt(x); }
float __fmodf_finite(float x, float y) { return std::fmod(x, y); }
double __pow_finite(double x, double y) { return std::pow(x, y); }
double __exp_finite(double x) { return std::exp(x); }
double __log_finite(double x) { return std::log(x); }
double __log10_finite(double x) { return std::log10(x); }
double __acos_finite(double x) { return std::acos(x); }
double __asin_finite(double x) { return std::asin(x); }
double __atan2_finite(double y, double x) { return std::atan2(y, x); }
double __sqrt_finite(double x) { return std::sqrt(x); }
double __fmod_finite(double x, double y) { return std::fmod(x, y); }

}  // extern "C"
