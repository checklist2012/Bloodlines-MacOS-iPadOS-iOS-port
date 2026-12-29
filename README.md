**Русский** | [English](README.en.md)

<p align="center">
  <img src="assets/branding/AppIcon.png" width="220" alt="Bloodlines">
</p>

<h1 align="center">Bloodlines</h1>

<p align="center">
  <strong>Bloodlines на Mac. Нативно, через Metal.</strong><br>
  Нативный ARM64-порт Vampire: The Masquerade – Bloodlines на macOS.
</p>

<p align="center">
  <strong><a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/tree/ipad-port">Перейти к версии для iPhone и iPad (iOS / iPadOS) →</a></strong><br>
  <a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/releases">Посмотреть релизы →</a>
</p>

**Минимальная версия: macOS 26.0, Apple Silicon.** Для мобильной версии требуется iOS / iPadOS 26.0 или новее.

Основано на [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal). Статическая перекомпиляция оригинальных x86 DLL в нативный код Apple Silicon; Direct3D 9 работает через Metal.

## Демонстрация

Запись игрового процесса на macOS.

![Bloodlines на Mac](assets/demo/macos-gameplay.gif)

[Видео (MP4)](assets/demo/macos-gameplay.mp4)

## Установка

**[Скачать Bloodlines.app.zip для macOS (Proton Drive) →](https://drive.proton.me/urls/RRGGKYT740#GKRhJKVk12dt)**

1. Скачайте `Bloodlines.app.zip` для Mac на Apple Silicon.
2. Распакуйте архив в «Загрузки» и запускайте `Bloodlines.app` прямо из этой папки в Finder. Не переносите в «Программы» и не используйте старую копию в Launchpad: исправления могут не работать.
3. Поместите свои лицензионные файлы игры в `~/Library/Application Support/Bloodlines/Game` либо выберите папку игры при первом запуске.

Готовые сборки размещены на Proton Drive, а не в GitHub Releases. Используйте только сборки и файлы, которые вы вправе использовать.

## Сборка из исходников

Нужны Mac на Apple Silicon с macOS 26+, Xcode, Homebrew LLVM, LDC, Python 3 и Git. SHA-256 требуемых DLL/ASI должны совпадать с [modules/hashes.txt](modules/hashes.txt). Не обходите проверку несовместимых DLL.

```sh
git clone --recursive https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port.git Bloodlines-MacOS-Metal
cd Bloodlines-MacOS-Metal
brew install llvm ldc
export LLVM="$(brew --prefix llvm)/bin"
sh tools/build_tools.sh
sh tools/rebuild_all.sh "$HOME/Downloads/VtMBUP"
sh tools/build_runtime.sh
sh tools/link_boot.sh
```

Для локальной сборки обычного приложения с иконкой:

```sh
sh tools/package_macos.sh
open build/macos/app
```

Получится `Bloodlines.app` и `Bloodlines.app.zip`. При первом запуске выберите свой каталог игры либо положите данные в `~/Library/Application Support/Bloodlines/Game`. Архив содержит локально скомпилированный игровой код; не публикуйте его.

Порт восстанавливает стандартные бинды Fire, Alt Fire и Feed в локальной конфигурации, не меняя оригинальные файлы. Настройки Gothic сохраняют штатное поведение. Базовый инвентарь восстанавливается при готовности игрока и таблиц предметов; выбранная дисциплина активируется штатной командой. В версии 1.0.2 исправлен вызов функций форматирования Python через CRT. При обновлении ранней сборки пересоберите модули `client`, `vampire` и `vampire_python21`. Для диагностики доступны `BL_INPUT_TRACE=1` и `BL_PYTHON_TRACE=1`.

## Запуск

```sh
cd build/tests
BL_WINDOW=1 ./boot "$HOME/Downloads/VtMBUP"
```

При наличии каталога Unofficial Patch мод запускается автоматически. Сохранения и настройки находятся в `~/Library/Application Support/Vampire The Masquerade - Bloodlines/`.

## Производительность

Удержание ресурсов Metal ограничено, графические улучшения desktop-версии остаются включёнными. При необходимости меняйте `BL_GPU_CACHE_FRAMES` (64–600) и `BL_GPU_SPARE_LIMIT` (16–64). Это экспериментальные параметры, а не гарантия определённого FPS. Остальные настройки описаны в технической документации.

Первое лицо с видимым телом — экспериментальная настройка Gameplay, выключенная по умолчанию для стабильности; можно включить вручную после проверки.

## Разработка

- [Техническая документация macOS и графические настройки](docs/MACOS-REFERENCE.md)
- [История портирования](PORTING_LOG.md)
- [Поддерживаемые SHA-256](modules/hashes.txt)

Права на игру и товарные знаки принадлежат их владельцам. Это неофициальный проект совместимости.

## Авторство

Автор логотипа — **zer0h**. Изображение используется для идентификации проекта на основании fair use; все права остаются у правообладателей.
