# Osorio-Post1-U10: Memorias del Computador

## Objetivo
Implementar y ejecutar un benchmark en C que mide la latencia de acceso a memoria
para arrays de distintos tamaños, observando empíricamente el efecto de la jerarquía
de caché (L1, L2, L3, RAM) sobre el rendimiento de los programas, e interpretar los
resultados en función de los conceptos de localidad espacial, líneas de caché y cache miss.

---

## Contexto Teórico

### Jerarquía de Memoria
Los computadores modernos organizan la memoria en una jerarquía de niveles. Cada nivel
ofrece un balance entre velocidad, capacidad y costo:

| Nivel     | Velocidad     | Capacidad típica | Gestionado por |
|-----------|---------------|------------------|----------------|
| Registros | ~0.3 ns       | Bytes            | Compilador/CPU |
| L1 Caché  | ~1 ns         | 32–64 KB         | Hardware       |
| L2 Caché  | ~4 ns         | 256–1280 KB      | Hardware       |
| L3 Caché  | ~10–20 ns     | 4–32 MB          | Hardware       |
| RAM       | ~60–100 ns    | GB               | SO             |
| Disco SSD | ~100.000 ns   | TB               | SO             |

Cuando el procesador necesita un dato, lo busca primero en L1. Si no está (cache miss),
lo busca en L2, luego L3, y finalmente en RAM. Cada nivel que falla añade latencia.

### Localidad Espacial y Temporal
- **Localidad espacial:** si se accede a una posición de memoria, es probable que
  pronto se acceda a posiciones cercanas. El hardware explota esto cargando una
  línea de caché completa (64 bytes en x86) ante cada miss.
- **Localidad temporal:** si se accede a una posición, es probable que se vuelva
  a acceder pronto. Los bucles que reutilizan variables aprovechan este principio.

### Líneas de Caché
La unidad mínima de transferencia entre niveles es la **línea de caché** (64 bytes
en arquitecturas x86/x86-64). Cuando ocurre un cache miss, se cargan los 64 bytes
completos que contienen el dato solicitado. El acceso secuencial aprovecha todos
los bytes de cada línea cargada; el acceso aleatorio típicamente solo usa 4-8 bytes
de cada línea, desperdiciando el resto.

### Cache Miss
Un cache miss ocurre cuando el dato solicitado no está en el nivel de caché consultado.
Existen tres tipos:
- **Compulsory miss:** primer acceso a un dato, nunca ha estado en caché.
- **Capacity miss:** el array es demasiado grande para caber en el nivel de caché.
- **Conflict miss:** dos datos compiten por el mismo conjunto de caché.

### TLB (Translation Lookaside Buffer)
El TLB es una caché especializada que almacena traducciones de direcciones virtuales
a físicas. Cuando un programa accede a una dirección de memoria, la CPU debe traducirla.
Si la traducción no está en el TLB (TLB miss), debe consultarse la tabla de páginas en
RAM, añadiendo latencia adicional. Para accesos aleatorios a arrays grandes (>1-2 MB),
los TLB misses se vuelven frecuentes y contribuyen significativamente a la latencia total.

---

## Prerrequisitos
| Requisito            | Detalle                                              |
|----------------------|------------------------------------------------------|
| Sistema operativo    | Ubuntu 26.04 LTS (WSL2) sobre Windows                |
| Compilador           | GCC 15.2.0                                           |
| Flags de compilación | `-O0` para deshabilitar optimizaciones               |
| Conocimientos previos| Programación en C, punteros, arrays, compilación gcc |
| Directorio de trabajo| `~/u10post1/`                                        |

---

## Topología de Caché del CPU (Checkpoint 1)
Detectada con el comando:
```bash
for i in 0 1 2 3; do
  echo -n "Cache level $i: "
  cat /sys/devices/system/cpu/cpu0/cache/index${i}/size 2>/dev/null || echo "N/A"
done
```

| Nivel        | Tamaño  |
|--------------|---------|
| L1 (data)    | 48K     |
| L1 (instruc) | 32K     |
| L2           | 1280K   |
| L3           | 12288K  |

Estos valores determinan los puntos de inflexión esperados en el benchmark.
Cuando el array supera cada nivel, los datos ya no caben y deben buscarse
en el siguiente nivel de la jerarquía, incrementando la latencia media por acceso.

---

## Pasos de Ejecución

### 1. Clonar el repositorio
```bash
git clone https://github.com/gumistan/osorio-post1-u10.git
cd osorio-post1-u10
```

### 2. Compilar con optimización deshabilitada
```bash
gcc -O0 -o cache_bench cache_bench.c
```
Se usa `-O0` para evitar que el compilador elimine los accesos a memoria
considerándolos "sin efecto", lo que alteraría los resultados del benchmark.

### 3. Ejecutar
```bash
./cache_bench
```

---

## Descripción del Código

### bench_seq()
Mide la latencia de acceso secuencial. Recorre el array de principio a fin en orden,
aprovechando la localidad espacial. El uso de `volatile` evita que el compilador
optimice y elimine los accesos. Se repite 100 veces para obtener una medición estable.

### bench_rand()
Mide la latencia de acceso aleatorio usando índices pre-mezclados con el algoritmo
Fisher-Yates. Esto garantiza que cada posición se accede exactamente una vez pero
en orden completamente aleatorio, destruyendo la localidad espacial y provocando
cache misses continuos para arrays que superan el tamaño de la caché.

### Tamaños de array evaluados
| Región esperada | Tamaños (KB)              |
|-----------------|---------------------------|
| Dentro de L1    | 4, 8, 16, 32              |
| Dentro de L2    | 64, 128, 256              |
| Dentro de L3    | 512, 1024, 4096           |
| Desborda RAM    | 16384, 65536              |

---

## Resultados y Análisis

### Checkpoint 2 — Acceso Secuencial
| Array (KB) | ns/byte |
|------------|---------|
| 4          | 0.736   |
| 8          | 0.753   |
| 16         | 0.772   |
| 32         | 0.732   |
| 64         | 0.804   |
| 128        | 0.760   |
| 256        | 0.786   |
| 512        | 0.756   |
| 1024       | 0.739   |
| 4096       | 0.873   |
| 16384      | 0.927   |
| 65536      | 0.901   |

El acceso secuencial mantiene latencias muy estables (~0.73–0.93 ns/byte) gracias
a la localidad espacial. El hardware prefetcher detecta el patrón secuencial y
precarga datos anticipadamente, minimizando los stalls por cache miss. En WSL2
los saltos no son tan pronunciados como en hardware nativo por la virtualización,
pero se observa un leve incremento sostenido a partir de 4096KB al superar L3.

### Checkpoint 3 — Acceso Secuencial vs Aleatorio
| Array (KB) | seq ns/B | rand ns/el | Factor |
|------------|----------|------------|--------|
| 4          | 0.867    | 1.233      | 1.4x   |
| 8          | 0.748    | 1.109      | 1.5x   |
| 16         | 0.937    | 1.164      | 1.2x   |
| 32         | 0.791    | 1.160      | 1.5x   |
| 64         | 0.841    | 1.255      | 1.5x   |
| 128        | 0.833    | 1.240      | 1.5x   |
| 256        | 0.782    | 1.237      | 1.6x   |
| 512        | 0.781    | 1.313      | 1.7x   |
| 1024       | 1.065    | 1.565      | 1.5x   |
| 4096       | 0.808    | 3.241      | 4.0x   |
| 16384      | 0.935    | 11.117     | 11.9x  |
| 65536      | 1.004    | 10.815     | 10.8x  |

### Interpretación de los saltos de latencia

**Región L1/L2 (4–512 KB):**
La latencia aleatoria es ligeramente mayor que la secuencial (~1.1–1.3 ns/el, factor ~1.5x).
El array cabe en L1 o L2, por lo que los cache misses se resuelven rápidamente dentro
de la caché del chip. La diferencia se debe al overhead de calcular índices aleatorios
y a la pérdida del efecto de prefetching.

**Salto L2→L3 en 1024–4096 KB (1.565 → 3.241 ns/el, factor 4x):**
El array supera L2 (1280K). Los accesos aleatorios generan cache misses de L2 frecuentes
que deben resolverse en L3. La latencia de L3 es significativamente mayor que L2,
lo que se refleja en el salto de 1.5 a 3.2 ns/elemento.

**Salto L3→RAM en 4096–16384 KB (3.241 → 11.117 ns/el, factor ~12x):**
El array supera L3 (12288K). Los accesos aleatorios deben ir a RAM principal para
resolverse. Este es el salto más dramático: la latencia se multiplica por casi 12x.
Adicionalmente, a partir de arrays de ~1-2 MB con acceso aleatorio, el TLB se satura
y aparecen TLB misses que añaden penalización extra por traducción de direcciones.

---

## Conclusiones

1. El acceso secuencial es hasta **12 veces más rápido** que el aleatorio para
   arrays grandes gracias a la localidad espacial y el hardware prefetcher.
2. Los puntos de inflexión de latencia coinciden con los tamaños de L2 y L3
   del procesador, confirmando empíricamente la jerarquía de memoria.
3. Para arrays que superan L3, los TLB misses se suman a los cache misses,
   amplificando la penalización del acceso aleatorio.
4. Al escribir código de alto rendimiento, es fundamental mantener los datos
   activos dentro de L1/L2 y favorecer patrones de acceso secuencial.

---

## Capturas de Pantalla
- `capturas/checkpoint1.png` — Topología de caché del CPU
- `capturas/checkpoint2.png` — Tabla de resultados acceso secuencial
- `capturas/checkpoint3.png` — Tabla comparativa secuencial vs aleatorio
