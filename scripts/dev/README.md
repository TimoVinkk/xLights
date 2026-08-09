# Dev scripts (GitHub-first)

No Visual Studio or wxWidgets required on your PC for **compile** verification — use GitHub Actions on branch `effect-blocks`.

## fetch-latest-artifact.ps1

Requires [GitHub CLI](https://cli.github.com/) (`gh auth login`):

```powershell
.\fetch-latest-artifact.ps1
```

Downloads the latest `xLights_Exe` artifact from **Effect Blocks Windows CI** into `..\..\artifacts\xLights_Exe`.

## run-from-artifact.bat

After extracting the artifact (or running the fetch script), set `XLIGHTS_ARTIFACT_DIR` to the folder containing `xLights.exe`, then:

```bat
run-from-artifact.bat
```

Manual fallback: GitHub → Actions → latest green run → Artifacts → download zip.
