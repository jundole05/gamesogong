#!/usr/bin/env bash
# Rebuild the adult LODW v010 set end to end. Run from the repository root.
#   tools/blender/build_lodw_v010.sh [log_dir]
#   START_AT=<step> tools/blender/build_lodw_v010.sh [log_dir]   # resume from a step
# Prints one "STEP <name> ok|fail" line per stage; full Blender logs go to log_dir.
set -u

BLENDER="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.2/blender.exe}"
LOG_DIR="${1:-${TMPDIR:-/tmp}/lodw_v010_logs}"
BASE=Resources/Characters/Human/Combat/HitDeath_v001/Parts/hum_adult_hit_death_v001.blend
DIR=Resources/Characters/Human/GameLODW_v010
SPEC=$DIR/Specifications
ASSEMBLY=$DIR/Examples/hum_adult_lodw_worn_sword_v010.blend
CLIPS=Resources/Characters/Human/Animations/SprintDodge_v001
mkdir -p "$LOG_DIR" "$CLIPS/Previews"

step() {
    local name=$1 marker=$2
    shift 2
    # START_AT=<step> resumes a failed build without redoing the earlier stages.
    if [ -n "${START_AT:-}" ] && [ "$name" != "$START_AT" ] && [ -z "${STARTED:-}" ]; then
        echo "STEP $name skipped"
        return
    fi
    STARTED=1
    if "$@" > "$LOG_DIR/$name.log" 2>&1 && grep -q "$marker" "$LOG_DIR/$name.log" && ! grep -q Traceback "$LOG_DIR/$name.log"; then
        echo "STEP $name ok"
    else
        echo "STEP $name fail (see $LOG_DIR/$name.log)"
        exit 1
    fi
}

step lodw ASSEMBLY_STATS "$BLENDER" -b "$BASE" --python tools/blender/make_lodw_assembly.py -- "$SPEC/lodw_assembly_config_v010.json"
step clips CLIPS_DONE "$BLENDER" -b "$ASSEMBLY" --python tools/blender/make_sprint_dodge.py -- "$CLIPS/Specifications/sprint_dodge_config_v001.json"
step gait GAIT "$BLENDER" -b "$ASSEMBLY" --python tools/blender/measure_gait.py -- "$CLIPS/Specifications/gait_v001.json" hum_walk_fwd hum_run_fwd hum_sprint_fwd
SHEET_FRAME_PX=300 SHEET_PER_ROW=8 step clip_sheet SHEET_DONE "$BLENDER" -b "$ASSEMBLY" --python tools/blender/render_clip_sheet.py -- "$CLIPS/Previews/sprint_dodge_frames_v001.png" hum_sprint_fwd hum_dodge
step split PART_SAVED "$BLENDER" -b --factory-startup --python tools/blender/split_lodw_parts.py -- "$SPEC/lodw_assembly_config_v010.json"
step glb GAME_GLB "$BLENDER" -b "$ASSEMBLY" --python tools/blender/export_lodw_game_glb.py -- "$SPEC/lodw_assembly_config_v010.json"
step seams SEAM_REPORT "$BLENDER" -b "$ASSEMBLY" --python tools/blender/check_lodw_seams.py -- "$SPEC/lodw_seams_v010.json" 1
step glb_check GLB_REPORT "$BLENDER" -b --factory-startup --python tools/blender/check_glb_part.py -- "$DIR/Exports/hum_adult_lodw_worn_sword_v010.glb" "$SPEC/lodw_glb_check_v010.json"
step render PREVIEWS_DONE "$BLENDER" -b "$BASE" --python tools/blender/render_lodw_assembly.py -- "$SPEC/lodw_render_config_v010.json"
echo ALL_STEPS_DONE
