/* core/UltraCrypt/UltraCryptMlKem.c
 * mlkem-native (third_party/mlkem-native, FIPS 203) as one compilation unit,
 * with UltraCanvas's settings: ML-KEM-768, its portable C, and no random
 * numbers of its own - UltraCryptKem.cpp hands it UltraCrypt's.
 * Author: UltraCanvas Framework
 */
#include "UltraCryptMlKem.h"

#define MLK_CONFIG_INTERNAL_API_QUALIFIER static

#include "mlkem_native.c"
