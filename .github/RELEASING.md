# Publishing both components

1. Bump both manifest versions, the adapter's exact driver dependency, both example manifests and both `PROJECT_VER` values together. Update installation commands, versioned links and the changelog.
2. In ESP-IDF 6.1.1 run `./tests/run`, `compote manifest lint components examples`, `python -m unittest discover -s tools` and `python tools/release.py check --tag vX.Y.Z`. Replace X.Y.Z with the stable version.
3. Push to main. Once CI passes, tag that commit with `git tag vX.Y.Z` and `git push origin refs/tags/vX.Y.Z`.

Only pushed tags matching the checked versions can publish. The [workflow](workflows/test.yml) runs the host tests and both examples on both SDKs, checks the packages, publishes the driver then the adapter, and attaches the two archives plus SHA256SUMS to the GitHub release. Verify the two registry examples from outside the checkout.

GitHub restricts the `esp-registry` environment to tags matching `v*.*.*`. In the rsispal registry namespace each component trusts this repository's `test.yml` workflow with that environment and no branch restriction. Only the registry job requests an OIDC token. No stored registry secret is needed.

For a transient failure, check existing versions and rerun failed jobs on the original tag. Never move a published tag. Ship corrections as a new version.
