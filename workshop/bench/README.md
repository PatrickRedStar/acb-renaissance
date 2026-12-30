# Стенд D3D9

Настоящие шейдеры и слои мода на выдуманных сценах и домах из архивов, без запуска игры. Программы лаборатории идут под Proton на другой машине с видеокартой, чтобы не мешать игроку.

```bash
python3 -IB tools/next.py --out workshop/build16/module
cd workshop/bench
bash build.sh ../.. ../build16/module ../build16        # → lab/, несколько минут; нужны maps/ и holds.bin набора, gfx_sh и gfx_hd игры
export ACB_BENCH_HOST=имя_ssh ACB_BENCH_DIR=/папка/стенда
bash bench.sh 'stone.exe' 'stencil.exe 1 0'            # → results/
python3 judge.py                                        # PASS или FAIL по правилам tests/lab_suite.py
bash rome.sh                                            # слой включён, выключен, модуль без слоя; затем rome.py
```

- `run-guest.sh` работает на стенде от обычного пользователя, в отдельном префиксе. `bench.sh` останавливается на первой ошибке видеодрайвера.
- `street.py` собирает улицу из настоящих домов вокруг заданной точки или ключа карты; `modules.py` модули без одного слоя; `src/` программы.
- `pairs.py`, `diff.py`, `grain.py`, `spot.py`: сравнение кадров. `trial.py`: опыт с одной правкой.

Проверено перед публикацией: `lab/` собирается для выпуска 15 целиком; `bench.sh` проверен на подменном ssh. **Сами программы после переноса на видеокарте не запускали.**
