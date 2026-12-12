#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 || -e $1 ]]; then
  echo "Usage: $0 NEW_BACKUP_DIRECTORY" >&2
  exit 2
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"
mkdir -m 700 -- "$1"
backup_dir="$(cd "$1" && pwd)"
compose=(docker compose --env-file .env.production -f docker-compose.production.yml)

restart_services() {
  "${compose[@]}" up -d backend worker
}

"${compose[@]}" stop backend worker
trap restart_services EXIT
"${compose[@]}" exec -T database pg_dump -U oceanwatch -d oceanwatch -Fc > "$backup_dir/postgres.dump"
"${compose[@]}" run --rm --no-deps -T --entrypoint tar backend -C /data/backend_data -cf - . > "$backup_dir/run-data.tar"
(
  cd "$backup_dir"
  sha256sum postgres.dump run-data.tar > SHA256SUMS
)
chmod 600 "$backup_dir"/*
echo "Backup written to $backup_dir"
