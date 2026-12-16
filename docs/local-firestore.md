# Local Firestore emulator

Start the emulator from the repository root with Docker Compose.

```bash
docker compose -f infra/local/compose.yaml up -d
```

It listens at `127.0.0.1:8085` and uses the demo project
`demo-knowledge-ingest`. The emulator keeps test data in memory while it runs.
Restart the API alone to test whether it can reload documents from Firestore.

## Verify the emulator

```bash
document='http://127.0.0.1:8085/v1/projects/demo-knowledge-ingest/databases/(default)/documents/localChecks/connectivity'
curl -fsS --retry 8 --retry-connrefused --retry-delay 1 \
  -X PATCH "$document" -H 'Content-Type: application/json' \
  -d '{"fields":{"status":{"stringValue":"ready"}}}'
curl -fsS "$document" | jq -e '.fields.status.stringValue == "ready"'
curl -fsS -X DELETE "$document"
```

## Connect the API when Firestore support is added

Use the project ID `demo-knowledge-ingest`, set `FIRESTORE_EMULATOR_HOST` to
`127.0.0.1:8085`, and configure the .NET Firestore client with `EmulatorOnly`
in the local test profile. The API can keep listening on `127.0.0.1:8080`.
Use test credentials and a test encryption implementation for local Drive
integration tests.

Stop and remove the emulator container with the following command.

```bash
docker compose -f infra/local/compose.yaml down
```
