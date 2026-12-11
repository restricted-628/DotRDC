#include <stdint.h>
struct sample { uint16_t x,y; uint32_t z; uint8_t r,g,b,a; };
extern struct sample reference[36][3];
extern unsigned triangles, oracle_errors;
int original_spot(float m[16], unsigned gain);
int native_spot(float m[16], unsigned gain);
