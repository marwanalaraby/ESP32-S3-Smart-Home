# Shared GitHub repository

Verified account: `marwanalaraby`. Authorized destination: the account's private repository **ESP32-S3-Smart-Home**.

Repository: https://github.com/marwanalaraby/ESP32-S3-Smart-Home

The requested name was checked through the GitHub connector and authenticated REST before creation. It was not found. The repository was then created with `private: true`, no template, no automatic README and no public visibility change. The connector does not expose repository creation, so the existing Windows Git Credential Manager authentication was used through GitHub REST. No token was printed, written into this project or embedded in the remote URL. GitHub CLI was not installed because existing Git authentication was sufficient.

This is the single shared team repository. The local branch is `main`; after the initial validated commit, it is pushed to `origin/main` with upstream tracking. The final commit hash, synchronization result and visibility verification are recorded in the Round 1 completion report. Do not copy this project into separate per-feature repositories.

## Team setup remaining

- Obtain teammates' GitHub usernames and grant appropriate collaborator access through repository settings. No invitations have been sent without named recipients.
- Confirm the team roster and retain the reported TA approval record. The repository does not establish that the university selection form was submitted.
- Share this private repository with the reviewer/instructor as required by the submission process. The PDF does not state that public visibility is required.

Use short feature branches and reviewed pull requests when teammates begin work. Agree on module ownership and a stable integration branch. Inspect `git diff --cached` before committing and keep secrets in ignored local files or later reviewed provisioning. `.gitignore` does not remove a secret that was already committed; no such secret is included in this foundation.

## Recovering the checkout

On an authenticated machine:

```powershell
git clone https://github.com/marwanalaraby/ESP32-S3-Smart-Home.git
Set-Location ESP32-S3-Smart-Home
python -m platformio run -e waveshare_n8r8
```

Do not put a personal access token in the URL or commit credentials. Keep repository visibility private unless the team explicitly authorizes a change.
