# Базовый набор gfx_hd: добавка

Основной конвейер лежит в `upstream/ai_textures`: `export_v4.py`/`export_v5.py` → Real-ESRGAN x4 → `build_v4.py`/`build_v5.py` → `gfx_hd` с `index.bin`. Здесь то, чего там не хватало, и две более новые версии (`sky.py`, `ndlite.py`).

- `up_v3.sh`, `up_v4.sh`: запуск увеличения. Нужен внешний `realesrgan-ncnn-vulkan`; цвет моделью x4plus, рельеф и альфа моделью animevideov3;
- `recap_all.sh`: предел крутизны карт высот;
- `boughs.py`, `leafcol.py`, `hathair.py`: ветки, цвет листвы, одна причёска;
- `sky.py`, `stars.py`: небо на процессоре теми же формулами, что в шейдере;
- `stone_put.py`: проверить и положить изменённые карты в игру;
- `labseq.py`: сравнение вариантов за один проход живой игры;
- `all_v3.sh`, `install_acb.sh`, `verify_one.sh`: старый путь через перепаковку `.forge`. Мод им больше не пользуется;
- `pad_check.py`, `pad_watch.sh`: обрывы беспроводного геймпада.

Полный прогон `gfx_hd` (16 ГБ) из этой копии заново не делали.
