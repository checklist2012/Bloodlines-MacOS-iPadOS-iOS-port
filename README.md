**Русский** | [English](README.en.md)

<p align="center">
  <img src="assets/branding/AppIcon.png" width="220" alt="Bloodlines">
</p>

<h1 align="center">Bloodlines</h1>

<p align="center">
  <strong>Bloodlines на iOS / iPadOS. Нативно, без JIT.</strong><br>
  Нативный ARM64-порт Vampire: The Masquerade – Bloodlines на iOS / iPadOS.
</p>

<p align="center">
  <strong><a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/tree/main">Перейти к версии для Mac (macOS) →</a></strong><br>
  <a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/releases">Посмотреть релизы →</a>
</p>

**Минимальная версия: iOS / iPadOS 26.0 (arm64).** Один универсальный IPA для iPhone и iPad. Поддержка iPhone добавлена, но ещё не проверена физически.

Основано на [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal). Статическая перекомпиляция, Metal, без JIT и jailbreak для работы runtime. Порт тестировался в разработке на iPad A16; мобильная сборка 1.0.2 требует повторной проверки на устройстве.

## Демонстрация

Запись игрового процесса на iPad A16.

![Bloodlines на iPad](assets/demo/ipad-gameplay.gif)

[Видео со звуком (MP4)](assets/demo/ipad-gameplay.mp4)

## Установка

**[Скачать Bloodlines.ipa для iOS / iPadOS (Proton Drive) →](https://drive.proton.me/urls/BSY5768YSW#xe0xgNvkwTqD)**

1. Скачайте универсальную `.ipa` для iPhone / iPad.
2. Установите её обычным способом или импортируйте в LiveContainer.
3. Откройте Bloodlines один раз и скопируйте свои лицензионные файлы игры в папку Game.
4. Запустите игру кнопкой Start.

Готовые сборки размещены на Proton Drive, а не в GitHub Releases. Используйте только сборки и файлы, которые вы вправе использовать.

## Сборка из исходников

Нужны Mac на Apple Silicon, Xcode с iPhoneOS SDK 26+, Homebrew, Python 3, Git и собственная совместимая GOG-версия игры. Предпочтителен Unofficial Patch 11.1; поддерживаются отдельные DLL 12.0, но исправления Windows Loader.exe автоматически не воспроизводятся.

```sh
git clone --recursive -b ipad-port https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port.git Bloodlines-iPadOS
cd Bloodlines-iPadOS
brew install llvm ldc
export LLVM="$(brew --prefix llvm)/bin"
xcode-select -p
xcrun --sdk iphoneos --show-sdk-version
```

Укажите свой каталог игры. **SHA-256 каждого необходимого DLL/ASI должен совпадать** с одной из записей в [modules/hashes.txt](modules/hashes.txt). Не обходите проверку: несовместимые версии имеют другие адреса.

```sh
GAME="$HOME/Downloads/VtMBUP"
python3 tools/check_game_hashes.py "$GAME"
sh tools/build_ios.sh "$GAME"
open build/ios/app
```

Результат сборки:

- `build/ios/app/Bloodlines.app`
- `build/ios/app/Bloodlines.ipa`

IPA по умолчанию не подписана. Используйте свой обычный способ подписи или импорта. Файлы игры копируются отдельно; локально слинкованную сборку храните у себя.

Для обновления только runtime, если версии DLL и инструментов не менялись:

```sh
git pull --ff-only
export LLVM="$(brew --prefix llvm)/bin"
REUSE_MODULES=1 sh tools/build_ios.sh "$HOME/Downloads/VtMBUP"
```

При первой сборке, замене DLL или транслятора уберите `REUSE_MODULES`. При переходе со старой версии на 1.0.2 сначала пересоберите `client`, `vampire` и `vampire_python21` с `TARGET=ios`.

## Файлы игры

Установите локальную IPA в настроенный LiveContainer либо обычным способом с совместимой подписью. Откройте Bloodlines один раз, не нажимая Start: приложение создаст папку Documents/Game.

- Обычная установка: Файлы → На iPhone/iPad → Bloodlines → Game.
- LiveContainer: откройте контейнер данных **именно Bloodlines**, а не общую папку LiveContainer. Типичный путь: `LiveContainer/Data/Application/<контейнер Bloodlines>/Documents/Game`. Расположение зависит от версии LiveContainer; используйте контейнер, созданный при первом запуске. Лаунчер сообщает найденный относительный путь игры.

```text
Documents/
├── Game/
│   ├── Bin/
│   ├── Vampire/
│   │   ├── maps/
│   │   ├── cfg/
│   │   └── ...
│   ├── Unofficial_Patch/
│   │   ├── maps/
│   │   ├── cfg/
│   │   └── ...
│   └── (остальные файлы вашей игры)
├── Saves/
└── vamplog.txt
```

Копируйте игру без изменения имён и регистра папок. Поддерживаются Game и Games, а также одна дополнительная вложенная папка. При наличии полноценного Unofficial Patch лаунчер покажет **Unofficial Patch detected** и запустит игру с `-game Unofficial_Patch`. Если мод не найден, используйте правильную структуру каталогов.

## Управление

- Левый плавающий стик — движение, правый — обзор.
- Кнопки 1–4 над панелью действий отправляют соответствующие цифровые клавиши. WASD включает дополнительные кнопки. Feed — F, Fire/Alt — кнопки мыши, Inv — I.
- Звук включён по умолчанию; можно выбрать ограничение 30 или 60 FPS.
- Консоль включена по умолчанию (`-console`). Кнопка **~** открывает её, **Keys** — клавиатуру iPad.
- Для ввода имени, работы с терминалом или кодовой панелью сначала выберите поле ввода в игре, затем нажмите Keys.
- При первом запуске устанавливаются бинды сенсорного управления; последующие изменения сохраняются. Пропускаются стартовые видеоролики, но не сюжетные сцены.

Порт восстанавливает стандартные бинды Fire, Alt Fire и Feed в локальной конфигурации, не меняя оригинальные файлы. Настройки Gothic сохраняют штатное поведение. Базовый инвентарь восстанавливается при готовности игрока и таблиц предметов; выбранная дисциплина активируется штатной командой. В версии 1.0.2 исправлен вызов функций форматирования Python через CRT. При обновлении ранней сборки пересоберите модули `client`, `vampire` и `vampire_python21`. Для диагностики доступны `BL_INPUT_TRACE=1` и `BL_PYTHON_TRACE=1`.

## Диагностика

После вылета откройте Bloodlines **не нажимая Start** и выберите Share last log. Либо отправьте `vamplog.txt` из Documents. Предыдущий лог — `vamplog.previous.txt`. При аварийном завершении без исключения проверьте также Настройки → Конфиденциальность и безопасность → Аналитика и улучшения → Данные аналитики, найдите отчёт приложения/LiveContainer или JetsamEvent.

Для подробной трассировки создайте файл `verbose-log.txt` в Documents перед запуском.

Перед обновлением сделайте резервную копию Documents/Saves. Если контейнер данных сохранён, повторно копировать игру при обновлении runtime не нужно.

Первое лицо с видимым телом — экспериментальная настройка Gameplay, выключенная по умолчанию для стабильности; можно включить вручную после проверки.

## Разработка

- [Сборка и диагностика iPadOS](ios/README.md)
- [Документация оригинального macOS-порта](docs/UPSTREAM-MACOS.md)
- [История портирования](PORTING_LOG.md)
- [Поддерживаемые SHA-256](modules/hashes.txt)

Права на игру и товарные знаки принадлежат их владельцам. Это неофициальный проект совместимости.

## Авторство

Автор логотипа — **zer0h**. Изображение используется для идентификации проекта на основании fair use; все права остаются у правообладателей.
