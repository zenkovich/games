# Мозгоферма

Прототип для o2. Игровое поле 9:16. Нажмите на грядку или ведите героя мышью, пальцем либо клавишами WASD. Нажатие на киоск направляет героя к разгрузке. Для покупки нажмите кнопку под полем, для выбора места новой грядки можно нажать на знак «+». После шести покупок остаётся продать 40 мозгов.

## Сборка

Из корневой папки проекта на Mac с CMake, Ninja и Xcode выполните

```sh
cmake --preset mac
cmake --build --preset mac --target Game GameTests GameUITests -j 8
ctest --test-dir build --output-on-failure -C Debug --parallel 4 -R '^Game(UI)?Tests/'
tools/Orchard/PlayMac.command
```

Для веб-версии нужен Emscripten из `~/emsdk` и Node.js. Сцену `Assets/Orchard.scn` уже создал тест `OrchardScene.GenerateBootstrap`. Изменения в `CreateOrchardScene` требуют повторной генерации сцены. Существующий файл тест оставляет без изменений.

```sh
bash tools/Orchard/web.sh
python3 -m http.server 17864 --bind 127.0.0.1 --directory Bin/WebAssembly
```

Игра доступна на `http://127.0.0.1:17864/Game.html`. Для запуска без сервера откройте `Work/Play.html` в Chrome. Обновление страницы начинает новый сеанс.

## Проверки и запись

В отдельном терминале при запущенном веб-сервере выполните

```sh
npm ci --prefix tools/Orchard
node tools/Orchard/check.cjs
node tools/Orchard/verify-offline.cjs
node tools/Orchard/play.cjs
ffmpeg -y -i Work/Videos/Orchard.webm -vf fps=30 -c:v libx264 -crf 18 -preset fast -pix_fmt yuv420p -c:a aac -b:a 128k -af volume=6dB -movflags +faststart Work/Gameplay.mp4
```

Playwright использует установленный Chrome. Сценарий проходит игру с нулевого баланса, сохраняет снимки в `Work/ScreenShots/` и результаты в `Work/verification.json`. Сценарий `check.cjs` отдельно выдаёт деньги для теста под нагрузкой. Для обычной сборки повторно создавать графику не требуется.

## Модели и материалы

Скрипты пересоздают ресурсы в `Assets/Orchard/`. Геометрия Сахура строится из параметрических поверхностей с проекцией лица `tools/Orchard/art/Face.png`, полученной по изображению пользователя. Последняя команда экспортирует статическую позу в `Work/Sahur.glb`.

```sh
node tools/Orchard/sculpt.cjs
node tools/Orchard/dusk.cjs
node tools/Orchard/geometry.cjs
node tools/Orchard/widgets.cjs
node tools/Orchard/model.cjs
```

Анимация и камера реализованы в `OrchardView.cpp`, композитинг света для Metal и WebGL в `OrchardLighting.inl`. Объекты сцены создаются при старте. В редакторе для просмотра нужно включить Play.
