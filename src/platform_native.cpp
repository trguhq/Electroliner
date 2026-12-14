// Hosted builds: lean on the C library.
#include <math.h>
#include <stdlib.h>
#include "base.h"
extern "C" {
void* el_alloc(usize n) { return malloc(n); }
void el_free(void* p) { free(p); }
double m_sin(double x) { return sin(x); }
double m_cos(double x) { return cos(x); }
double m_tan(double x) { return tan(x); }
double m_exp(double x) { return exp(x); }
double m_log(double x) { return log(x); }
}
