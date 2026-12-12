#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 || ! -d $1 ]]; then
  echo "Usage: $0 BACKUP_DIRECTORY" >&2
  exit 2
fi

backup_dir="$(cd "$1" && pwd)"
(
  cd "$backup_dir"
  sha256sum --check SHA256SUMS
)

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"
compose=(docker compose --env-file .env.production -f docker-compose.production.yml)

"${compose[@]}" build backend
"${compose[@]}" up -d --wait database
relation_count="$("${compose[@]}" exec -T database psql -U oceanwatch -d oceanwatch -Atc "SELECT count(*) FROM pg_class WHERE relkind='r' AND relnamespace='public'::regnamespace")"
if [[ $relation_count != 0 ]]; then
  echo "Restore requires an empty database in a fresh Compose project" >&2
  exit 1
fi
if ! "${compose[@]}" run --rm --no-deps -T --entrypoint sh backend -c 'test -z "$(find /data/backend_data -mindepth 1 -print -quit)"'; then
  echo "Restore requires an empty run volume in a fresh Compose project" >&2
  exit 1
fi

"${compose[@]}" exec -T database pg_restore -U oceanwatch -d oceanwatch --no-owner < "$backup_dir/postgres.dump"
"${compose[@]}" run --rm --no-deps -T --entrypoint tar backend -C /data/backend_data -xf - < "$backup_dir/run-data.tar"
echo "Data restored. Start the full stack with docker compose --env-file .env.production -f docker-compose.production.yml up -d --wait"
