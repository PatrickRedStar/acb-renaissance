# Зацепы и holds.bin

Игра хранит точки, за которые цепляется герой, отдельно от сеток (класс GuidanceSystem). Слой `next/holds` чуть высветляет кромку настоящих зацепов, а карты проверяются на то, что зацепы не слились со стеной.

```bash
python3 workshop/holds/holds.py                                   # архивы → supports.tsv и кэши, минуты
python3 next/holds/make.py --holds workshop/holds --maps workshop/build15/maps --out workshop/build15/holds.bin
python3 workshop/holds/test.py                                    # правила на придуманной стене
```

Проверено: 17945 опор, `holds.bin` выпуска 15 повторяется побайтно.

- `contrast.py КАРТЫ`: яркость передней грани каждого зацепа против стены ниже и выше. Прогонять после любой перерисовки камня, кирпича и штукатурки.
- `view.py`, `run/`: один настоящий дом на процессоре со старыми и новыми картами.
- `layers.py`, `prep.py`, `emit.c`, `props.c`: не закрывают ли детали окон и предметы настоящие зацепы.
- `census.py`, `tone.py`, `drawcheck.py`: откуда взяты пороги `next/holds/make.py`.
