/* EXOLab v0.13.21 - private M-103 mount calibration.
 * Offsets are in the AttachToUnit local space. Preserves the successful
 * left-side +X placement; inverts the +Y adjustment to -Y while preserving the lowered +Z.
 * No game memory access; safe to unit-test standalone.
 */
#ifndef EXOLAB_M103_MOUNT_CALIBRATION_H
#define EXOLAB_M103_MOUNT_CALIBRATION_H
#define ML_M103_MOUNT_SIDE_M    (0.55f)
#define ML_M103_MOUNT_FORWARD_M (-0.22f)
#define ML_M103_MOUNT_HEIGHT_M  (0.30f)
static inline void ml_m103_mount_offset(float position[3]) {
 position[0] += ML_M103_MOUNT_SIDE_M;
 position[1] += ML_M103_MOUNT_FORWARD_M;
 position[2] += ML_M103_MOUNT_HEIGHT_M;
}
#endif
