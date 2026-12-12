# Launch readiness record

Updated 12 December 2026.

The released Community Edition v0.1.0 has an automated clean-install test. The private Compose deployment in this branch adds a controlled single-organisation route. It does not establish the commercial Online Edition described in [ROADMAP.md](../ROADMAP.md).

## Implemented and checked

- The C++ scoring engine, report formats, API persistence and React review workflow are covered by the existing test suite.
- The API now publishes queued work after upload staging. A separate PostgreSQL worker claims runs and requeues interrupted work on restart. Local tests exercise that recovery with SQLite as a test database.
- The private gateway requires HTTPS and a password for every route. Direct host ports for the API and database are absent. Upload size and origin checks are applied before run reservation. The production map build makes no external tile requests.
- [CI run 25](https://github.com/drmshoaib/OceanWatch/actions/runs/48904967136) passed on commit `028b52f`: Ubuntu and Windows builds, the Community Edition demo, and a clean private-stack build. The private check denied unauthenticated access, uploaded the sample through the browser, reopened its report after container recreation, and restored a matched database and run-volume backup into a fresh Compose project.

## Evidence needed before taking real customer data

1. Run Phase 2 with a permitted historical AIS source, representative volume and documented licence. Record input hashes, malformed-row counts, throughput, peak memory and repeatability. Establish which scoring statements the data supports.
2. Repeat the CI backup-and-restore procedure on a separate host with the planned backup storage. Measure the recovery time and confirm report hashes.
3. Deploy under the chosen domain and verify certificate issuance, renewal, monitoring, backup schedule and access revocation. Review the privacy notice, retention period, security contact and data-processing terms for the intended customers.
4. Test capacity and upload policy against expected customer files. Set service limits and a support procedure from those measurements.

Model-based anomaly detection remains conditional on the Phase 2 baseline and the Phase 3 evaluation in the roadmap. No learned model is promoted by this deployment. A public, multi-tenant commercial service also requires per-customer isolation and account management. Those are separate release decisions; one private instance can serve one organisation after its data and operating requirements are met.
