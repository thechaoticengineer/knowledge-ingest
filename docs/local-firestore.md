# Local Firestore emulator

Use Docker Engine 28.0.0 or later with Docker Compose. The emulator relies on
loopback port isolation. [Docker port publishing](https://docs.docker.com/engine/network/port-publishing/)

Start the emulator from the repository root.

```bash
docker compose -f infra/local/compose.yaml up -d
```

It listens at `127.0.0.1:8085` and uses the demo project
`demo-knowledge-ingest`. The emulator keeps test data in memory while it runs.
Restart the API alone to test whether it can reload documents from Firestore.

## Verify the emulator

Run this check on Linux with Bash, `curl`, and `jq`. Each run uses its own
document ID and checks ownership before deleting the document.

```bash
(
  set -euo pipefail
  api='http://127.0.0.1:8085/v1'
  documents='projects/demo-knowledge-ingest/databases/(default)/documents'
  id=$(cat /proc/sys/kernel/random/uuid)
  marker=$(cat /proc/sys/kernel/random/uuid)
  name="$documents/localChecks/$id"
  document="$api/$name"
  payload=$(jq -nc --arg marker "$marker" '{fields:{check:{stringValue:$marker}}}')

  cleanup() {
    local response status deletion
    response=$(curl -sS -w '\n%{http_code}' "$document") || return
    status=${response##*$'\n'}
    case $status in
      404) return 0 ;;
      200) ;;
      *) printf 'Could not check the document before cleanup (HTTP %s).\n' "$status" >&2; return 1 ;;
    esac
    deletion=$(jq -ec --arg name "$name" --arg marker "$marker" '
      if .name != $name then error("Unexpected Firestore document")
      elif .fields.check.stringValue != $marker then {}
      elif (.updateTime | type) != "string" or .updateTime == "" then
        error("Missing Firestore update time")
      else {writes:[{delete:$name,currentDocument:{updateTime:.updateTime}}]}
      end
    ' <<<"${response%$'\n'*}") || return
    if [[ $deletion != '{}' ]]; then
      curl -fsS -H 'Content-Type: application/json' -d "$deletion" "$api/$documents:commit" >/dev/null
    fi
  }
  trap cleanup EXIT

  curl -fsS --retry 8 --retry-connrefused --retry-delay 1 \
    -X POST "$api/$documents/localChecks?documentId=$id" \
    -H 'Content-Type: application/json' -d "$payload" >/dev/null
  curl -fsS "$document" | jq -e --arg marker "$marker" '.fields.check.stringValue == $marker'
)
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
