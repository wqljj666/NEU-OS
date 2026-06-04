#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

tests=(
  "$SCRIPT_DIR/test_smoke.sh"
  "$SCRIPT_DIR/test_open_semantics.sh"
  "$SCRIPT_DIR/test_format.sh"
  "$SCRIPT_DIR/test_format_version.sh"
  "$SCRIPT_DIR/test_exclusive_lock.sh"
  "$SCRIPT_DIR/test_default_users.sh"
  "$SCRIPT_DIR/test_passwd.sh"
  "$SCRIPT_DIR/test_paths.sh"
  "$SCRIPT_DIR/test_tree.sh"
  "$SCRIPT_DIR/test_create_with_content.sh"
  "$SCRIPT_DIR/test_command_feedback.sh"
  "$SCRIPT_DIR/test_text_with_spaces.sh"
  "$SCRIPT_DIR/test_unlink.sh"
  "$SCRIPT_DIR/test_open_inode_reuse.sh"
  "$SCRIPT_DIR/test_open_modes.sh"
  "$SCRIPT_DIR/test_permissions.sh"
  "$SCRIPT_DIR/test_access_control.sh"
  "$SCRIPT_DIR/test_directory_permissions.sh"
  "$SCRIPT_DIR/test_directory_mutation_permissions.sh"
  "$SCRIPT_DIR/test_groups.sh"
  "$SCRIPT_DIR/test_stat_df.sh"
  "$SCRIPT_DIR/test_stat_variants.sh"
  "$SCRIPT_DIR/test_internal_metadata.sh"
  "$SCRIPT_DIR/test_load_large_index.sh"
  "$SCRIPT_DIR/test_multi_level_index.sh"
  "$SCRIPT_DIR/test_persistence.sh"
  "$SCRIPT_DIR/test_recursive_delete_df.sh"
  "$SCRIPT_DIR/test_directory_truncate.sh"
  "$SCRIPT_DIR/test_edges.sh"
  "$SCRIPT_DIR/test_misc_commands.sh"
  "$SCRIPT_DIR/test_link_copy_move.sh"
)

for test_script in "${tests[@]}"; do
  echo "==> $(basename "$test_script")"
  bash "$test_script"
done

echo "All black-box tests passed."
