# Training the bird detector on a PC

For Windows with an RTX 5080 (Linux is the same but for the paths). The result is three files for the camera's image engine.
Nothing here touches a camera. All commands go into PowerShell.

You need about 25 GB of free disk space (pictures about 14 GB, lists 3 GB, PyTorch and the rest) and a connection that can
take a download of about 35 GB.

## 1. Set up (once)

1. Install Python 3.13, 64-bit, from [python.org](https://www.python.org/downloads/windows/), and Git from
   [git-scm.com](https://git-scm.com/download/win).
2. Update the NVIDIA driver.
3. Get the code and the packages:

```powershell
cd C:\
git clone -b claude/project-thread-d6knxg https://github.com/xulfr/caduceus-om5
git clone -b feat-dsp https://github.com/atx/fenykl
cd C:\caduceus-om5\tools\nn\train
py -3.13 -m venv C:\birdenv
C:\birdenv\Scripts\python -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cu132
C:\birdenv\Scripts\python -m pip install numpy opencv-python
C:\birdenv\Scripts\python -c "import torch; print(torch.__version__, torch.cuda.get_device_name())"
```

The last line must name the RTX 5080. If it fails, pick "Stable, Windows, Pip, CUDA" on
[pytorch.org](https://pytorch.org/get-started/locally/) and use the command it gives. An RTX 50 card needs CUDA 12.8 or later.

## 2. Pictures (once)

```powershell
C:\birdenv\Scripts\python data.py C:\birds
```

This takes up to 40,000 pictures with birds and 40,000 without from Open Images V7, and up to 3,000 of each kind for
validation and for the final test. It can be stopped and started again: what is there is kept.

## 2b. Where the eyes are (once, about 5 hours; leave it out for a detector of birds alone)

Open Images does not say where a bird's eye is. Two vision models with open weights each point at it, and only what both
agree on is used. They take 27 GB of disk space, and one at a time fits a card of 16 GB: run nothing else on it.

```powershell
C:\birdenv\Scripts\python -m pip install transformers accelerate
C:\birdenv\Scripts\python eyes.py point C:\birds --model Qwen/Qwen3-VL-4B-Instruct --batch 24
C:\birdenv\Scripts\python eyes.py point C:\birds --model allenai/Molmo3-4B --batch 16
C:\birdenv\Scripts\python eyes.py join C:\birds
```

Both can be stopped and started again. With `*-eyes.json` in `C:\birds`, the steps below train, measure and export the eyes too.

## 3. A short trial, then the training

```powershell
C:\birdenv\Scripts\python train.py C:\birds C:\birdtry --epochs 1
C:\birdenv\Scripts\python train.py C:\birds C:\birdrun
```

The trial shows that the card, the memory and the pictures work, and how long an epoch takes; the full run is 60 epochs. After
every epoch a line goes to `log.txt`. If it stops (Ctrl+C, a restart), the same command goes on from the last epoch.

- "CUDA out of memory": add `--batch 32`.
- The card is often idle: the processor is the limit. Try `--workers 16`, or fewer if memory runs short.

The network is measured every fifth epoch and after the last, and the best one is kept as `best.pt`. How to read such a line: `all` is the average precision at half overlap (AP50; 1.0 is perfect), then the same for small, medium and
large birds. `false at 0.3` is the share of pictures without a bird in which one is reported, at that score. nsud reports
0.68 and 6.8 % for their own network, on other pictures, so the numbers compare only roughly. `eye` is the share of birds
with an eye in sight that are found with the eye in the right place (within 5 % of the bird's size, or 4 pixels).

The run of 2026-12-31 (2 to 2.4 minutes an epoch), on the test pictures: `all` 0.700, `small` 0.236, `medium` 0.418, `large`
0.797, `eye` 0.775. Its scores are low even for right boxes: a subject should start at 40 %, not 50 %.

## 4. The engine's files

```powershell
C:\birdenv\Scripts\python export.py C:\birds C:\birdrun --fenykl C:\fenykl
```

It measures the network on the test pictures twice, with floating point and with the engine's whole numbers. The two lines
should be close (within about 0.02). It must end with "the two whole-number models agree". `C:\birdrun` then has:

| File | What |
|---|---|
| `BIRD.DSP` | the program for the image engine |
| `BIRD.BIN` | its list, the weights and where the results are |
| `BIRD.TXT` | the layers and the estimated time |
| `bird.npz`, `best.pt`, `log.txt` | the weights and the training log |

Zip `C:\birdrun` and attach it to the project. It holds no pictures.

Optional, about 12 minutes: the emulator runs those two files on one picture.

```powershell
$env:PYTHONPATH = "C:\fenykl\py"
C:\birdenv\Scripts\python ..\package_check.py C:\birdrun C:\path\to\a\picture.jpg
```

## 5. What made it better (2027-01-01)

The model of 2026-12-31 was taken further in three steps. All measured on the same 6,000 test pictures as the camera sees them
(`bench.py`), at the score that 13 % of the pictures without a bird pass:

| | First | Step 1 | Step 3 | The teacher |
|---|---|---|---|---|
| Bird found, whole picture | 81.2 % | 86.0 % | 89.9 % | 95.2 % |
| Bird found, close-up pass | 62.7 % | 69.4 % | 73.6 % | 84.6 % |
| AP50, whole | 0.698 | 0.731 | 0.779 | 0.869 |

```powershell
# the birds' heads, by the same two vision models as the eyes (about 2 hours each), and small copies to load faster
C:\birdenv\Scripts\python eyes.py point C:\birds --what heads --model Qwen/Qwen3-VL-4B-Instruct --batch 24
C:\birdenv\Scripts\python eyes.py point C:\birds --what heads --doubt --model allenai/Molmo3-4B --batch 16
C:\birdenv\Scripts\python eyes.py join C:\birds --what heads
C:\birdenv\Scripts\python small.py C:\birds
# 1. from the first model, with views like the camera's, more weight on small birds and on boxes that fit (4.5 hours)
C:\birdenv\Scripts\python train.py C:\birds C:\run2 --epochs 75 --echo 2 --small 0.5 --fit 4 --start C:\birdrun\best.pt
# 2. a network five times as wide, too slow for the camera (3.5 hours), and which pictures the small one gets wrong
C:\birdenv\Scripts\python train.py C:\birds C:\teacher --epochs 60 --wide 5 --small 0.5 --fit 4
C:\birdenv\Scripts\python weigh.py C:\birds C:\run2 C:\weights.json
# 3. the small one learns from the wide one (4 hours; its best epoch was the 30th)
C:\birdenv\Scripts\python train.py C:\birds C:\run3 --epochs 60 --echo 2 --small 0.5 --fit 4 --start C:\run2\best.pt --weights C:\weights.json --teacher C:\teacher\best.pt
C:\birdenv\Scripts\python bench.py C:\birds C:\birdrun C:\run2 C:\run3 C:\teacher
```

Step 1 began from a 20-epoch trial with the same settings, not from the first model itself. `bench.py` prints `least`, the score at
which a subject should start (FIND_START): it moves from model to model, so take it over with each. It was 0.11, 0.22 and -0.08.
Do not measure or export while a training runs: the memory runs out and the training stops.

`h8` has 12 channels since step 1, the last four for the head, and BIRD.BIN has HED1 at 216: the camera's reader must know both.

### Animals

The same with other pictures (D470, D471). `C:\animals` is the first animal network's folder (`data.py C:\animals --group animals --have
C:\birds`); the second takes what is on the disk, with many birds among the pictures without an animal:

```powershell
C:\birdenv\Scripts\python data.py C:\animals2 --group animals --have C:\birds C:\animals --local --birds 60000 --without 33000 --with-birds 17000
# eyes.py as above with --of animal: heads by Qwen, eyes by both, join eyes, heads by Molmo (--doubt), join heads; then small.py
C:\birdenv\Scripts\python weigh.py C:\animals2 C:\animalrun1 C:\weights-animals.json --sure C:\birds\train.json
C:\birdenv\Scripts\python train.py C:\animals2 C:\animalteacher --epochs 50 --wide 5 --rate 1e-3 --small 0.5 --fit 4 --start C:\teacher\best.pt
C:\birdenv\Scripts\python train.py C:\animals2 C:\animalrun2 --epochs 60 --echo 2 --small 0.5 --fit 4 --start C:\animalrun1\best.pt --weights C:\weights-animals.json --teacher C:\animalteacher\best.pt
```

## Licences

Only Open Images V7 is used: annotations CC BY 4.0, pictures listed as CC BY 2.0. `C:\birds\*-credits.csv` names each picture's
author, page and licence; keep those files, and publish them with the weights if the weights are ever published. Open Images
does not guarantee the licence of each picture. CUB-200-2011, NABirds and COCO are left out on purpose (D176).
