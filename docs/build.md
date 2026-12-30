# Сборка из исходников и упаковка выпуска

Игра для сборки не нужна и не запускается. Всё собирается в новых папках вне репозитория.

## Что нужно

Python 3.10+, bash, Clang с целью `i686-pc-windows-gnu`, LLD (`lld-link`), `llvm-dlltool`, заголовки MinGW для i686. Если заголовки лежат не в `/usr/i686-w64-mingw32/include`, задайте `MINGW_INC`.

## Модуль и прослойка

```bash
W=$(mktemp -d)
python3 -IB tools/next.py --out "$W/build/module"     # $W/build/module/dist/gfx_roma01.dll, около 7 с
python3 -B tools/overlay_proxy.py --out "$W/proxy"    # $W/proxy/dist/d3d9.dll
sha256sum "$W/build/module/dist/gfx_roma01.dll" "$W/proxy/dist/d3d9.dll"
```

Сборка воспроизводима побайтно. Для выпуска 15:

```
f0ade7db384f2bab2a48e45682c6b0776e1b3049a2b7324a5d81bb20aaf7a1de  gfx_roma01.dll
7649c11a4220eae867484fb5db7f1be113aae02013ae77bfb4fabe50cd744f5c  d3d9.dll
```

`tools/next.py` берёт `upstream/gfx`, воспроизводит базовый модуль y9 и по очереди применяет слои `next/<слой>/apply.py` из списка `LAYERS`. Слой можно исключить: `--without lod`. `tools/overlay_proxy.py` сначала собирает исходную прослойку, сверяет её с `stable/d3d9.dll` и только потом добавляет загрузку `gfx_r01`.

Каталог `dist/` в репозитории хранит более раннюю пробную сборку для `tools/overlay_trial.py` и тестов; выпуск собирается заново командами выше.

## Чего в репозитории нет

- **Текстуры** `gfx_hd` и `gfx_r01`: получены из текстур игры, лежат только в архивах выпуска. Скрипты, которыми их делали: `upstream/ai_textures` и [workshop](../workshop/README.md).
- **`holds.bin`**: список краёв из данных лазания игры. Делается из своей копии игры: [workshop/holds](../workshop/holds/README.md) разбирает архивы, `next/holds/make.py` ([описание](../next/holds/README.md)) собирает файл. Для упаковки положите готовый файл в `$W/build/holds.bin`.

## Тесты

```bash
nice -n 15 bash tests/cpu.sh      # геометрия, шейдеры, установщик на синтетических данных; игра не нужна
```

## Упаковка выпуска

```bash
OUT=/путь/вне/репозитория
tools/pack_release.sh textures gfx_r01 ПАПКА_gfx_r01 "$OUT"      # части до 1,9 ГБ и gfx_r01.sha256
tools/pack_release.sh textures gfx_hd  ПАПКА_gfx_hd  "$OUT"      # части и gfx_hd.sha256, общий textures.sha256
tools/pack_release.sh core 15 "$W/build" "$W/proxy/dist/d3d9.dll" "$OUT"
```

Сначала текстуры: основной архив забирает `textures.sha256`, по нему `install.sh` проверяет скачанные части. Части текстур: независимые zip без сжатия (данные уже сжаты), открываются любым распаковщиком. Все архивы получаются одинаковыми при повторной упаковке тех же файлов.

Основной архив устроен как папка игры: в корне `d3d9.dll`, `gfx_roma01.dll`, `gfx_auto.txt`, `dxvk.conf` и `gfx_r01/holds.bin`, в папке `acb-renaissance/` лежат `install.sh`, `uninstall.sh`, `install.bat`, `uninstall.bat`, `manifest.sha256`, `textures.sha256` и тексты. Части текстур начинаются с папок `gfx_hd/` и `gfx_r01/`. Поэтому распаковка всех архивов в папку игры уже является установкой.

## Проверка установщиков

`tests/install.sh` (входит в `tests/cpu.sh`) проверяет `install.sh` и `uninstall.sh` на выдуманной папке игры: отказы, резервную копию, возврат, ручную распаковку.

`install.bat` на Windows не запускался. Его проверяли под Wine в отдельном префиксе на выдуманной папке игры: поиск через реестр Steam и `libraryfolders.vdf`, отказы, установку, удаление. В Wine нет `tar` и рабочего `certutil -hashfile`, их заменяли пакетными файлами (для этого в `install.bat` есть переменная `ACB_TEST_SHIMS`), так что настоящие `tar.exe` и `certutil.exe` Windows не проверены.
