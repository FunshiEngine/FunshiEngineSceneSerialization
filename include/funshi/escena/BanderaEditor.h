/*
    FunshiEngineSceneSerialization - Formato de escena de FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

    SPDX-License-Identifier: Apache-2.0
*/
#ifndef FUNSHI_ESCENA_BANDERAEDITOR_H
#define FUNSHI_ESCENA_BANDERAEDITOR_H

#include <string>

namespace funshi::escena {

struct EstadoEditor {
    // El editor tiene la escena abierta con cambios que no guardo. Escribir la
    // escena ahora pisaria esos cambios (o el editor pisaria los nuestros).
    bool cambiosSinGuardar = false;
    // Proceso del editor que dejo la bandera; 0 si no se sabe.
    int pid = 0;
};

// Lee <carpetaMemory>/.editor_dirty igual que
// VigilanteEscenaExterna::hayCambiosSinGuardarEnDisco del motor:
// - sin archivo: no hay cambios;
// - "pid=<n>" de un proceso que ya no existe: la bandera es de un editor que se
//   cerro mal; se borra y no hay cambios;
// - cualquier otro caso (proceso vivo, sin pid o pid ilegible): hay cambios.
EstadoEditor estadoEditor(const std::string& carpetaMemory);

}  // namespace funshi::escena

#endif
