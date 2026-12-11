# FunshiEngineSceneSerialization

Biblioteca C++17 que lee y escribe el formato de escena de FunshiEngine (el indice
`SceneBBDDObjetos.txt`, los binarios `Scene/ObjectN<id>.db`, el manifiesto `SceneSceneAssets.json` y los
`.prefab`) sin nada de runtime: sin OpenGL, fisica, audio ni carga de mallas.

La comparten los motores (FunshiEngineOpenGL, Vulkan, DirectX, Kromax), FunshiEngineCLI y FunshiEngineMCP,
para que el formato viva en un solo lugar.

Estado: en diseño.
