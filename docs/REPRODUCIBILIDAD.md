# Reproducibilidad byte a byte

El proyecto está diseñado para que **la misma semilla produce la misma partida,
byte a byte, en cualquier máquina y cualquier compilador**. Esto no es un
añadido: es la base que permite grabar una partida y reproducirla exactamente,
y que las pruebas automáticas sean fiables.

La reproducibilidad está distribuida por **responsabilidad** en dos librerías:
- `libs/rng/` — el generador determinista.
- `libs/record/` — el formato binario versionado con suma.

## Los tres pilares

### 1. Generador PRNG propio (`libs/rng/`)

`rng::RandomEngine` es un xorshift64* + mezcla splitmix64, implementado en
`libs/rng/src/random.cpp`. **No** usa `std::mt19937` ni
`std::uniform_int_distribution`, porque el estándar C++ no especifica cómo
calcula `uniform_int_distribution`: libstdc++ (Linux), MSVC STL (Windows) y
libc++ (macOS) pueden devolver secuencias distintas para la misma semilla. Con
un algoritmo fijado en el código, la misma semilla da la misma secuencia siempre.

```cpp
rng::RandomEngine a(42);
rng::RandomEngine b(42);
// a y b producen EXACTAMENTE la misma secuencia.
```

### 2. Huella determinista (`libs/domain/`)

`domain::Board::fingerprint()` y `game::Session::fingerprint()` calculan una firma
FNV-1a de 64 bits sobre el estado canónico (tablero + turno + estado +
historial). Dos partidas con la misma huella son idénticas byte a byte. Se
puede comparar entre ejecuciones, entre plataformas y en las pruebas.

### 3. Formato de registro propio (`libs/record/`)

`record/serializer.hpp` define un formato binario **propio** (no JSON, no
texto):

Versión **2** del formato (19 bytes de cabecera): añade el tamaño del tablero
(`side`) y la K en línea (`k`), porque el juego ya es N×N con K en línea.

```
offset  tamaño  campo
0       4       magia "TTT1"
4       2       versión del formato (uint16) = 2
6       8       semilla de la IA (uint64)
14      1       nivel de la IA (0 fácil, 1 normal, 2 invencible)
15      1       jugador que empieza ('X' u 'O')
16      1       lado del tablero N (3..15)
17      1       K en línea (3..N)
18      1       número de jugadas (0..255)
19      2*n     jugadas: (jugador 1 byte, casilla 1 byte)
19+2n   8        FNV-1a de 64 bits de todos los bytes anteriores
```

Total: `19 + 2*n + 8` bytes. Los ficheros de la versión 1 (cabecera de 17
bytes) se rechazan: el des-serializador comprueba la versión antes de leer.

Reglas que garantizan la reproducibilidad:
- Anchuras fijas y orden de bytes fijado a mano (no depende de la máquina).
- **No** se escribe ninguna ruta, hora, nombre de usuario ni versión de
  compilador: mismo juego => mismos bytes.
- La suma de comprobación (`FNV-1a`) detecta ficheros corruptos o de otra versión.

```cpp
record::Record reg;
reg.seed = 42;
reg.level   = ai::Level::Invincible;
reg.first = domain::PLAYER_X;
reg.moves = {{domain::PLAYER_X, 4}, {domain::PLAYER_O, 0}, ...};

record::Bytes bytes = record::serialize(reg);   // determinista
std::optional<record::Record> cargado = record::deserialize(bytes);  // valida suma

game::Session game;
ai::Engine motor(ai::Level::Invincible, 0);
record::reproduce(reg, game, motor);         // reconstrucción exacta
```

## Determinismo de compilación

Los objetos compilados son **idénticos byte a byte** entre dos compilaciones con
las mismas flags. El CI incluye un job `determinismo` que compila
`libs/domain/src/board.cpp` dos veces y compara con `cmp`.

## Cómo usarlo en la práctica

- **Grabar una partida**: cuando termina una partida vs IA, se serializa a
  `game.ttt` (formato binario propio).
- **Reproducirla**: el frontend carga `game.ttt`, valida la suma, reconstruye
  la partida y la reproduce paso a paso.
- **Pruebas**: cada librería tiene su suite; `tests/test_serializer.cpp` comprueba
  que la misma semilla produce la misma huella, que la serialización es byte a
  byte idéntica, y que la suma detecta corrupción.

## Qué no se garantiza

- La **compilación** del frontend SDL depende de la versión de SDL2 instalada;
  el dominio y las librerías sí son 100 % portables.
- El binario final (con SDL) no es idéntico entre Linux y Windows por las
  dependencias del sistema, pero **las librerías sí**, y las partidas grabadas
  (formato propio) son idénticas.
