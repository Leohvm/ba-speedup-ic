#!/bin/bash
#SBATCH --mail-type=ALL
#SBATCH --mail-user=lennard.niclas.scharein@hhi.fraunhofer.de
#SBATCH --job-name=imco_test
#SBATCH --output=logs/imco_%A_%a.out
#SBATCH --error=logs/imco_%A_%a.err
#SBATCH --time=02:30:00
#SBATCH --cpus-per-task=1
#SBATCH --array=0-24
#SBATCH --mem=2G

source "/etc/slurm/local_job_dir.sh"
set -euo pipefail

# ============================================================
# CONFIGURATION
# ============================================================
# Paths
IMG_DIR="/data/cluster/sequences/users/schwarz/grayImagesPGM/SELECTED/"
DEST_DIR="/data/cluster/users/scharein/dat"
TESTBIN="/data/cluster/users/scharein/ba-speedup-ic/bin/imco"

# Modes to test
TESTING_MODES=(3 4 5 6 7 8 9 10 11)
for ((i=12; i<=67; i+=5)); do
    TESTING_MODES+=("$i")
done
# imco parameters
MIN_QP=22
MAX_QP=42
DELTA_QP=2
BLOCK_SIZE="8x8"
PRUNE=2
NUMRUNS=5

# ============================================================
# SETUP
# ============================================================


if [[ ! -x "$TESTBIN" ]]; then
    echo "ERROR: Cannot find executable: $TESTBIN"
    exit 1
fi

mkdir -p "$DEST_DIR"

TMP_BASE="${LOCAL_JOB_DIR}"
WORK_DIR="$TMP_BASE/imco_${SLURM_JOB_ID}_${SLURM_ARRAY_TASK_ID:-0}"
mkdir -p "$WORK_DIR"

# Cleanup on exit
trap "rm -rf $WORK_DIR" EXIT

echo "Job ID: ${SLURM_JOB_ID:-N/A} | Array: ${SLURM_ARRAY_TASK_ID:-N/A} | Work: $WORK_DIR"

# ============================================================
# SELECT IMAGE FOR THIS TASK
# ============================================================

mapfile -t IMAGES < <(find "$IMG_DIR" -maxdepth 1 -type f -readable -name "*.pgm"  | sort)

if (( ${#IMAGES[@]} == 0 )); then
    echo "ERROR: No images found in $IMG_DIR"
    exit 1
fi

TASK_ID=${SLURM_ARRAY_TASK_ID:-0}
if (( TASK_ID >= ${#IMAGES[@]} )); then
    echo "ERROR: Task ID $TASK_ID >= number of images ${#IMAGES[@]}"
    exit 1
fi

IMG="${IMAGES[$TASK_ID]}"
BASENAME="${IMG##*/}"
BASENAME="${BASENAME%.*}"


# ============================================================
# COPY IMAGE TO NODE FOR FASTER ACCESS
# ============================================================

LOCAL_IMG="$WORK_DIR/$BASENAME.${IMG##*.}"
echo "[$(date)] Copying image to node: $LOCAL_IMG"
cp "$IMG" "$LOCAL_IMG"


# ============================================================
# RUN MODES SEQUENTIALLY
# ============================================================

for NUMMODES in "${TESTING_MODES[@]}"; do
    DAT="$DEST_DIR/${BASENAME}_modes${NUMMODES}.dat"

    echo "[$(date)] Running modes=$NUMMODES"

    "$TESTBIN" test \
        -o "$LOCAL_IMG" \
        -minQP "$MIN_QP" \
        -maxQP "$MAX_QP" \
        -deltaQP "$DELTA_QP" \
        -bs "$BLOCK_SIZE" \
        -numModes "$NUMMODES" \
        -prune "$PRUNE" \
        -numRuns "$NUMRUNS" \
        > "$DAT" 2>/dev/null
done

echo "SUCCESS | Image: $IMG | Saved in: $DEST_DIR)"