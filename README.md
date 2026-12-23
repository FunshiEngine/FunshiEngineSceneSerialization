# FunshiEngineSceneSerialization

Biblioteca C++17 que lee y escribe el formato de escena de FunshiEngine sin nada de runtime: sin OpenGL,
física, audio ni carga de mallas. Sigue byte a byte el formato que escribe FunshiEngineOpenGL v0.6.3:

- el índice `Memory/Binarios/SceneBBDDObjetos.txt`;
- un binario por objeto en `Memory/Binarios/Scene/ObjectN<id>.db`;
- el manifiesto `Memory/Binarios/SceneSceneAssets.json`, con rutas relativas a la raíz de assets;
- los `.prefab`;
- la bandera `Memory/.editor_dirty` del editor.

La usa primero FunshiEngineOpenGL y después FunshiEngineMCP, para que el formato viva en un solo lugar.

## Qué soporta

Lee y escribe 20 componentes: `Transform`, `Color`, `Model`, `Material`, `SpriteRenderer`,
`CameraComponent`, `Light`, `AudioSource`, `RigidBody`, `CubeCollider`, `EsfereCollider`, `Script`
(con sus campos `SerializeField`), `PropiedadesEscena`, los del Canvas (`Canvas`, `RectTransformUI`,
`ImagenUI`, `PanelUI`, `TextoUI` y `BotonUI`) y `EfectoPantalla`. Los demás componentes del motor se conservan
como un bloque de bytes sin tocar, así que cargar y guardar una escena nunca pierde datos.

`Material` se escribe en la versión 3 (`FMtC`) salvo que sea doble cara (`dobleCara`, en JSON
`doubleSided`): ahí sale en la versión 4 (`FMtD`), que agrega un byte de banderas. Así un material
común queda idéntico al de antes y lo leen también los motores anteriores.

`RigidBody` se escribe en la versión 3 salvo que tenga capa de colisión (`capa`, 0..31), CCD (`ccd`:
0 apagado, 1 siempre, 2 automático) o no pueda dormir (`puedeDormir`); ahí sale en la versión 4, con
esos tres campos al final. En JSON son `layer`, `ccd` y `canSleep`.

`PropiedadesEscena` va solo en la raíz (`ObjectN0.db`) y es su último componente: luz ambiente, niebla,
gravedad y fondo 2D. Su bloque lleva marca, versión y largo, así que los campos que agregue una versión
nueva se saltan al leer.

Los elementos de un Canvas son objetos hijos (a cualquier profundidad) del objeto que tiene el
componente `Canvas`; cada uno lleva `RectTransformUI` (anclas, pivote, posición y tamaño respecto al
padre) y un componente visual. Sus bloques también llevan marca, versión y largo.

`EfectoPantalla` aplica un shader de postproceso del proyecto (`.frag`/`.glsl`) a la imagen de la escena,
fijo en una cámara (modo `camera`) o en una zona del mundo (modo `zone`: caja o esfera con el Transform
del objeto y una distancia de mezcla en el borde). Guarda intensidad, orden en la cadena, prioridad,
fundidos y los valores de los uniforms del shader (`float`, `vec2`, `vec3`, `vec4`, `color` o `texture`).
Su bloque también lleva marca, versión y largo.

Igual que el motor, un objeto que no se puede leer no impide cargar el resto: queda en el árbol con
su error y sus bytes originales, que se vuelven a escribir tal cual.

## Uso

```cmake
include(FetchContent)
FetchContent_Declare(funshi_escena
    GIT_REPOSITORY https://github.com/FunshiEngine/funshienginesceneserialization.git
    GIT_TAG v0.0.02)
FetchContent_MakeAvailable(funshi_escena)
target_link_libraries(mi_programa PRIVATE funshi::escena)
```

Si el proyecto ya tiene el target `nlohmann_json::nlohmann_json`, la biblioteca lo usa; si no, descarga
nlohmann/json 3.11.3.

```cpp
#include "funshi/escena/Escena.h"
using namespace funshi::escena;

const RutasEscena rutas = RutasEscena::desdeMemoria("MiJuego/Memory");
OpcionesEscena opciones;
opciones.raizAssets = "MiJuego/srcDemo";  // la raíz de assets del proyecto

Resultado<Escena> cargada = Escena::cargar(rutas, opciones);
if (!cargada.ok()) { /* cargada.error() */ }
// Sin índice la escena queda vacía, sin raíz: se empieza una nueva.
Escena escena = cargada->vacia() ? Escena::nueva(opciones) : std::move(*cargada);

Resultado<NodoEscena*> casa = escena.crear("Casa");
if (casa.ok()) {
    Light luz;
    luz.tipo = Light::Puntual;
    (*casa)->objeto.agregar(luz);
}
Estado guardado = escena.guardar(rutas);
```

Pasá siempre la raíz de assets del proyecto. Igual que el motor, los `.db`, el manifiesto y los `.prefab`
guardan las rutas de assets relativas a ella, y la biblioteca las devuelve absolutas al cargar. Sin la
raíz, las rutas quedan tal como están en disco.

Un proyecto puede tener varias escenas. `funshi/escena/Escenas.h` lee y escribe el índice
`Memory/Escenas.json` (el mismo que usa el editor): cada escena tiene un id fijo, un nombre único y el
prefijo de sus archivos. Sin índice, el proyecto tiene una sola escena en `Binarios/Scene`, como siempre.

```cpp
#include "funshi/escena/Escenas.h"
namespace escenas = funshi::escena::escenas;

escenas::Indice indice;
std::string error;
if (!escenas::leer(escenas::rutaIndice("MiJuego/Memory"), indice, error)) { /* error */ }
const escenas::Entrada* nivel = escenas::buscarPorNombre(indice, "Nivel 1");
const RutasEscena rutasNivel = RutasEscena::desdePrefijo("MiJuego/Memory", nivel->prefijo);
```

`funshi/escena/Json.h` convierte objetos y componentes a JSON y aplica cambios desde JSON, con las
mismas claves que FunshiEngineCLI.

## Compilar y probar

```sh
cmake -B build -DFUNSHI_ESCENA_ASAN=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

El CI corre las pruebas en Linux (GCC con ASan y UBSan) y en Windows (MSVC). Un tercer trabajo compila
FunshiEngineOpenGL con `tests/motor/GenerarEscenas.cpp`, genera escenas con el motor real y comprueba
que la biblioteca las lee sin avisos, las reescribe con los mismos bytes y usa los mismos valores por
defecto que el motor. Para correr esas pruebas con escenas propias, apuntá `FUNSHI_ESCENA_FIXTURES` a la
carpeta generada.

## Licencia

Apache 2.0. Ver [LICENSE](LICENSE).
