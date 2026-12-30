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
0.68 and 6.8 % for their own network, on other pictures, so the numbers compare only roughly.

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

## Licences

Only Open Images V7 is used: annotations CC BY 4.0, pictures listed as CC BY 2.0. `C:\birds\*-credits.csv` names each picture's
author, page and licence; keep those files, and publish them with the weights if the weights are ever published. Open Images
does not guarantee the licence of each picture. CUB-200-2011, NABirds and COCO are left out on purpose (D176).
