# BUILDING THE CODEC

## Windows with Visual Studio

1. Create solution file for Visual Studio
```
> mkdir build\vs2026
> cd build\vs2026
> cmake ..\..
```
2. Open Visual Studio solution "build\vs2026\imco.slnx"
3. Build codec with Visual Studio

## Linux/WSL with GCC/Clang

1. Create Makefile
```
> mkdir -p build/cxx
> cd build/cxx
> cmake ../..
```
2. Build codec
```
> cd build/cxx
> make -j
```


# RUNNING THE CODEC

## with Config files

---

The codec can be used with PGM images. For this a Folder is needed at the project file level.
(It is also assumed that the codec has been built.)

### Example: Running the encoder & decoder
Run: ```./bin/imco encode -c configs/encode.cfg```  
- creates bitstream `str.bin` 
- creates encoder reconstruction `enc.pgm`   

After encoding, run```./bin/imco decode -c configs/decode.cfg```  
- creates reconstructed image `dec.pgm`  

**Check Diffrences:**```diff -q enc.pgm dec.pgm```


### Example: Run everything for a single QP /Test for multiple QPs
Encoder, decoding, and PSNR/bit rate measurement can be run together (without file output) by
```
> ./bin/imco run -c configs/run.cfg
```
For multiple QPs u run:  
```
> ./bin/imco test -c configs/test.cfg
```
This just prints out the following values:
- QP value ,bit rate ,PSNR org vs dec , PSNR enc vs dec (**should be inf**), encoding time
, decoding time

## with Command Line Parameter

---

### Example: Test a Prune Method (Intra Prediction Preselect of Modes)
Runs Codex with SATD, on specific test settings
```
> ./bin/imco test -o ./pgm/kodim07.pgm -minQP 22 -maxQP 42 -deltaQP 2 -bs 8x8 -numModes 5 -prune 2
```
-  numModes has to be a value between 1-67 (one - all modes)

There is a Long list of Pruning Modes u can select from:

| prune | Description                |
|-------|----------------------------|
| 1     | SAD                        |
| 2     | SATD                       |
| 3     | Grad SOBEL                 |
| 4     | Grad Prewitt               |
| 5     | Grad EV                    |
| 6     | most popl.                 |
| 7     | SAD (-Rate)                |
| 8     | SATD (-Rate)               |
| 9     | QP-based switch            |
| 10    | Learned SATD ver1*         |
| 11    | Learned SATD ver2*         |
| 12    | Learned SATD ver3*         |
| 13    | Learned Block adj.         |
| 14    | Learned Block + SATD ver1* |

*The Learning Modes are explained in the section below
### Example: Train Estimated SATD Cost vs real Cost
Runs Codex with SATD, on specific test settings, writes Data to a chosen path
```
> ./bin/imco train -o ./pgm/kodim07.pgm -minQP 22 -maxQP 42 -deltaQP 2 -bs 8x8 -numModes 5 -prune 1 -path dat/train/ver3/output.csv
```
Is used for learning Prune Modes 10-12, with different learning objectives.

### Example: Train real Cost and Block Data
Runs Codex with RDO, on specific test settings, writes Data to a chosen path
```
> ./bin/imco train -o ./pgm/kodim07.pgm -minQP 22 -maxQP 42 -deltaQP 2 -bs 8x8 -numModes 5 -prune 2 -path dat/train/ver3/output.csv
```
Is used for learning Prune Mode 13-14.

### Overview Learning Objectives


| prune | Description                                     | Objective                                               |
|-------|-------------------------------------------------|---------------------------------------------------------|
| 10    | Learned SATD ver1*                              | $c^* = w\cdot c + b$                                    |
| 11    | Learned SATD ver2*                              | $c = D + w_\hat{\lambda} \cdot \hat{\lambda} \cdot R$   |
| 12    | Learned SATD ver3* **REMOVED**                  | $c = w_1 \cdot D + w_2 \cdot \hat{\lambda} \cdot R + b$ |
| 13    | Learned Block adj.                              | Block x W + SATD                                        |
| 14    | Learned Block + SATD ver1* **REMOVED**          | Block x W + $c^* = w\cdot c + b$                        |
| 15    | Learned Lambda + Learned SATD ver1* **REMOVED** | see above                                               |

Note:  
$\hat{\lambda} = \sqrt{\lambda} $   
Some of the Modes were removed because they didnt seem to promising.

## with Bash Shell scripts

---
### Example: Run All Images

```bash
bash tools/runAllImages.sh ./pgm/full/ ./dat/DATA_DIR/num_modes_MODE MODE > /dev/null
```
- Replace DATA_DIR with the directory u wanna save the `.dat` files.
- Replace MODE for the number of Modes to test

### Example: Run All Modes
```bash
bash tools/runAllModes.sh ./pgm/full/ ./dat/DATA_DIR/
```
- Replace DATA_DIR with the directory u wanna save the `.dat` files.

### Example: Training for local
```bash
bash tools/local_training.sh pgm/BVI-classB/ dat/train_BVI-classB/ MODE
```
- Replace MODE for the number of Modes to test
### Example: Slurm Script for Cluster (on HHI HPC CPU)
1. Edit training.sh to fit Job
2. Create `SELECTED_pMODE_m5_t{}/` Directory
2. Run Job
```BASH
sbatch -p PARTITION training.sh
```
3. push results as a `.tar` into /results/ folder
# Evaluation Tools
## Setup Python Environment

---
### Create/Activate Environment

Create your own Python Environment of your choice (for example with venv)
```
python -m venv ./venv
source ./venv/bin/activate
```

### Required Packages
```
pip install -r requirements.txt
```
Note: Not all packages are actually required, you can also manually setup your own venv

## Python Scripts

---
### BDRate
### statsMode
### statsSATD
## Bash Scripts

---
### plotting PSNR

# pytorch Scripts
## preprocessing
## cost adjustment Learning

---
### ver1 Single
### ver2 Lambda
### ver3 Cross
## block adjustment Learning

---
### Matrix based








