# Private OceanWatchAI deployment

This deployment serves one organisation on a Linux host with Docker Compose. Caddy provides HTTPS and password access. FastAPI accepts bounded uploads, PostgreSQL stores run state, and a separate worker executes queued analyses. The backend, worker and gateway share the run volume. The browser uses the gateway's `/api` route and does not request external map tiles.

The Community Edition remains the local, unauthenticated installation. Use `docker-compose.production.yml` explicitly for a private deployment. Do not combine the two Compose files.

## Prerequisites

- A Linux host with Docker Engine and the Compose plugin, sufficient storage for AIS inputs, reports and backups, and inbound TCP ports 80 and 443.
- A DNS name pointing to the host. Caddy obtains a certificate through automatic HTTPS. Keep both ports reachable for certificate issuance and renewal. The host operator controls DNS, firewall rules and patching.
- An operator account name and password. Use a long random password and share it through an approved channel.

## Configure

Run these commands from the repository root. Replace `watch.example.org` in `.env.production` with the real DNS name. The public origin must include the scheme and any nonstandard port.

```bash
cp .env.production.example .env.production
mkdir -p deploy/secrets
chmod 700 deploy/secrets
python3 -c 'import pathlib,secrets; p=pathlib.Path("deploy/secrets/postgres_password"); p.write_text(secrets.token_urlsafe(48)+"\n"); p.chmod(0o600)'
docker run --rm -it caddy:2.11.9-alpine caddy hash-password
```

The final command prompts for the operator password and prints its hash. Save `operator <hash>` in `deploy/secrets/users.caddy`, one account per line, then set file mode `600`. Caddy accepts hashed passwords in its [basic authentication directive](https://caddyserver.com/docs/caddyfile/directives/basic_auth), and its [password command](https://caddyserver.com/docs/command-line#caddy-hash-password) reads the password from a terminal without echoing it. The password file and `.env.production` are excluded from Git and the Docker build context. Check them before copying or packaging the repository. Keep a separate copy of the database password for restoration.

```bash
chmod 600 deploy/secrets/users.caddy .env.production
docker compose --env-file .env.production -f docker-compose.production.yml config -q
docker compose --env-file .env.production -f docker-compose.production.yml up -d --build --wait
```

Open `https://<your-domain>/` and sign in. The gateway protects the dashboard, API and report downloads. The backend and database have no host ports. The maximum request body is 70 MB at Caddy; the API permits at most 64 MiB of uploaded files per run. Analysis runs use a 120-second engine timeout. The worker runs one analysis at a time. A restarted worker requeues interrupted analyses and runs them again using the saved input files. After three interrupted attempts, the run is marked failed for operator review. The report records input and configuration hashes for review.

The private API requires the configured public origin on uploads. Browser uploads supply this header. API scripts should set `Origin: https://<your-domain>` and authenticate through the gateway.

## Operations

Check services and logs with `docker compose --env-file .env.production -f docker-compose.production.yml ps` and the same prefix followed by `logs --tail=100 backend worker gateway database`. Treat logs as operational data because engine diagnostics can contain input-derived text. Rotate the gateway password by replacing its hash in `users.caddy` and restarting the gateway. Caddy manages certificate renewal in the `caddy-data` volume.

Back up PostgreSQL and the run volume as one consistent pair. The script stops the API and worker during the snapshot and restarts them when it finishes. Use a new backup directory each time.

```bash
bash scripts/backup_private_deployment.sh /secure/backups/oceanwatch-2026-12-12
```

Store the dump, volume archive, `.env.production` and secret files in restricted, encrypted backup storage. A restore needs the same database password and matching run volume. On a separate host with a fresh Compose project and the matching configuration, run:

```bash
bash scripts/restore_private_deployment.sh /secure/backups/oceanwatch-2026-12-12
docker compose --env-file .env.production -f docker-compose.production.yml up -d --wait
```

The restore script checks backup hashes and refuses a database or run volume that already contains data. The CI job exercises the restore into a separate Compose project. `docker compose down --volumes` destroys the live database, reports and Caddy certificate state.

Run updates against a tested commit. Keep a database dump and run-volume archive before updating images or code. The schema currently uses the initial Alembic revision; any future schema change must include and test a migration. Monitor disk usage, failed runs, container restarts and certificate renewal. Set host-level backup and monitoring schedules according to the organisation's retention policy.

## Scope of this deployment

HTTP Basic access is suitable for a small, private group whose members may see all submitted runs. There are no per-user permissions, account recovery, deletion workflow or audit trail of individual reads. Do not place different customers in one deployment. The operator must set an appropriate privacy notice, retention period and incident contact before accepting third-party AIS data. The software licence is MIT; AIS source and protected-area data licences remain separate. The deterministic risk score is an analyst triage measure, not a legal finding.

The CI private-deployment job builds this Compose file from a clean checkout and uses disposable credentials on `localhost`. It checks unauthenticated denial, a browser upload, completion, report download and persistence after container recreation. Public-domain certificate issuance, backups, restoration, capacity on representative data and external security review require a real deployment and operational evidence.
