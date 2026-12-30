# Карта прогресса

Показывает, что в сохранении собрано, а что осталось: сундуки, флаги, перья, башни, лавки.

```bash
python3 workshop/progress/static.py            # один раз на версию игры: архивы → static.json
python3 workshop/progress/build.py файл.SAV    # → progress-map-data.json
python3 workshop/progress/mapimage.py          # карта Рима 2048x2048 из архивов
```

`sav.py` разбирает сохранение, `loc.py` тексты игры. Модули чтения архивов берутся из `../archives`. Сохранение только читается. Все результаты содержат данные игры или игрока и в Git не попадают.
