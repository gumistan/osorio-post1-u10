#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

/* Número de repeticiones para promediar y reducir ruido en la medición */
#define REPEAT 100

/* Tamaños de array a evaluar en bytes, organizados por región de caché esperada */
#define N_SIZES 12

/* -----------------------------------------------------------------------
 * bench_seq: mide la latencia media de acceso SECUENCIAL a un array de
 * n_bytes bytes. El acceso secuencial aprovecha la localidad espacial:
 * cada línea de caché cargada (64 bytes) es usada completamente antes
 * de ser reemplazada, minimizando los cache misses.
 * Retorna: nanosegundos por byte accedido.
 * ----------------------------------------------------------------------- */
double bench_seq(size_t n_bytes) {
    /* volatile evita que el compilador elimine los accesos como "sin efecto" */
    volatile char *arr = (volatile char *)malloc(n_bytes);
    if (!arr) return -1.0;

    /* Inicializar el array para que las páginas estén mapeadas en RAM */
    memset((void*)arr, 1, n_bytes);

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    /* Acceso secuencial: i aumenta de 1 en 1, máxima localidad espacial */
    for (int r = 0; r < REPEAT; r++)
        for (size_t i = 0; i < n_bytes; i++)
            (void)arr[i]; /* lectura que fuerza el acceso real a memoria */

    clock_gettime(CLOCK_MONOTONIC, &t1);
    free((void*)arr);

    /* Calcular nanosegundos totales y dividir entre total de accesos */
    double ns = (t1.tv_sec - t0.tv_sec)*1e9
              + (t1.tv_nsec - t0.tv_nsec);
    return ns / (REPEAT * (double)n_bytes);
}

/* -----------------------------------------------------------------------
 * bench_rand: mide la latencia media de acceso ALEATORIO a un array de
 * n_bytes bytes. Usa índices pre-mezclados con Fisher-Yates para garantizar
 * que cada elemento se accede exactamente una vez pero en orden aleatorio.
 * El acceso aleatorio destruye la localidad espacial: cada acceso carga
 * una línea de caché diferente, generando cache misses continuos para
 * arrays que superan el tamaño de la caché.
 * Para arrays > ~1-2 MB también aparecen TLB misses adicionales.
 * Retorna: nanosegundos por elemento accedido.
 * ----------------------------------------------------------------------- */
double bench_rand(size_t n_bytes) {
    size_t n = n_bytes / sizeof(int);

    int    *arr = (int    *)malloc(n * sizeof(int));
    size_t *idx = (size_t *)malloc(n * sizeof(size_t));
    if (!arr || !idx) return -1.0;

    /* Inicializar array e índices */
    for (size_t i = 0; i < n; i++) { arr[i] = i; idx[i] = i; }

    /* Mezcla Fisher-Yates: produce una permutación aleatoria uniforme
     * de los índices, garantizando acceso aleatorio sin repetición */
    for (size_t i = n-1; i > 0; i--) {
        size_t j = rand() % (i+1);
        size_t tmp = idx[i]; idx[i] = idx[j]; idx[j] = tmp;
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    /* volatile sum evita que el compilador elimine el bucle por "suma no usada" */
    volatile long sum = 0;

    /* Acceso aleatorio: cada iteración salta a una posición impredecible,
     * imposibilitando el prefetching del hardware */
    for (int r = 0; r < REPEAT; r++)
        for (size_t i = 0; i < n; i++)
            sum += arr[idx[i]];

    clock_gettime(CLOCK_MONOTONIC, &t1);
    free(arr); free(idx);

    double ns = (t1.tv_sec-t0.tv_sec)*1e9+(t1.tv_nsec-t0.tv_nsec);
    return ns/(REPEAT*(double)n);
}

/* -----------------------------------------------------------------------
 * main: ejecuta ambos benchmarks para cada tamaño de array e imprime
 * una tabla comparativa. Los tamaños están organizados para cubrir
 * las regiones L1, L2, L3 y RAM según la topología del CPU detectada.
 * ----------------------------------------------------------------------- */
int main(void) {
    /* Tamaños en bytes organizados por región de caché esperada:
     * L1 (48K):   4K, 8K, 16K, 32K
     * L2 (1280K): 64K, 128K, 256K
     * L3 (12288K):512K, 1024K, 4096K
     * RAM:        16384K, 65536K                                          */
    size_t sizes[N_SIZES] = {
        4*1024,         8*1024,         16*1024,        32*1024,
        64*1024,        128*1024,       256*1024,
        512*1024,       1024*1024,      4*1024*1024,
        16*1024*1024,   64*1024*1024
    };

    printf("%-12s %10s %12s\n", "Array(KB)", "seq ns/B", "rand ns/el");
    printf("%-12s %10s %12s\n", "---------", "--------", "----------");

    for (int i = 0; i < N_SIZES; i++) {
        double seq = bench_seq(sizes[i]);
        double rnd = bench_rand(sizes[i]);
        printf("%-12zu %10.3f %12.3f\n", sizes[i]/1024, seq, rnd);
    }

    return 0;
}
