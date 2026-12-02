# WILDBAND — Plugin Jam submission and Freqlab distribution

**Status:** proposed release-engineering contract, 2026-12-01 (America/Chicago). Documentation only; no account setup, upload, build, installation, listing, publication or spending authorized by this PR. The owner requested that the contest route be documented. No Freqlab feasibility gate has passed.

## 1. Two channels, one qualified release

The [official Plugin Jam rules](https://www.theaudioprogrammer.com/events/plugin-jam-rules) (§§3–8, verified 2026-12-01) require entry through the **Plugin Jam page on Freqlab**, not merely a GitHub Release. GitHub remains the canonical source, development history, release tags, corresponding-source archives and optional independently qualified binary distribution. Freqlab is the mandatory Jam submission and community download/voting channel. The Shortwav Labs website may link to both once approved.

| Item | Requirement / WILDBAND decision |
|---|---|
| Registration | Owner confirms registration and eligibility; one entry per person/team. No entry fee. |
| Deadline | 2027-01-31 23:59 Pacific (2027-02-01 01:59 Central / 07:59 UTC). Do not rely on post-deadline fixes being judged. |
| Binary | At least one working signed plugin (AU, VST3 or CLAP; macOS and/or Windows), notarized on macOS. Preserve planned AUv2 + VST3; standalone alone is ineligible. |
| Scope | macOS-first; Windows, CLAP and AUv3 are not added as requirements. Confirm any optional format separately. |
| Source | Public GitHub repository with OSI-approved licence; current AGPL-3.0-only policy unchanged. Exact tagged source and complete corresponding source per [LICENSING.md](LICENSING.md). |
| Media | YouTube or Vimeo demo no longer than 3 minutes; disclose reused code and licensed third-party material. Promotional rights for the submission media must be cleared. |
| Price | Free during Jam; remains free when marketplace launches unless owner later changes/removes it. No licensing enforcement, activation or paid tier for this build. |
| Voting | Freqlab community voting after submissions, then top-ten judging and February 12 finale. No coordinated or fake ratings. |
| Terms | Jam rules plus marketplace terms/privacy apply. Owner reviews current terms and listing guidelines before agreeing or publishing. |

The [event page](https://www.theaudioprogrammer.com/events/plugin-jam) says sponsor tooling is optional and new Freqlab accounts get ten cloud credits during the Jam (one credit/platform/build); ask #jam-help if needed. This does **not** confirm arbitrary independently built binary uploads. The exact Jam entry form/instructions are not established by the public docs; the event page says details will be emailed. Recheck official rules, Discord announcements and submission instructions before the final entry.

## 2. Distribution decision tree (not yet verified in the portal)

**Preferred if supported:** keep Shortwav Labs' clean, pinned CMake build and local signing/notarization pipeline; attach the exact qualified binaries through the Jam portal if organizers confirm that this is supported, including how the marketplace validation is satisfied. Do not assume a normal ZIP attachment or product download link counts.

**Documented fallback to qualify early:** Freqlab Express (prefer over Studio since we already have our own editor/agents), import existing JUCE/CMake project without changing framework, run local build, cloud build macOS AU/VST3 with No Licensing, select signing credentials, pass Freqlab Standard, download and qualify the artifacts, attach build to a draft release in Distro. Studio can also import the project. Import stays in place but may add settings or modify CMake when format editing is enabled: disable that, review diffs, and do not allow automatic changes to IDs, formats or pins. Studio's preview uses CLAP; this is not a Jam mandate. No CLAP wrapper solely to satisfy preview without a separate review.

Normal Distro docs describe linking completed cloud builds, then release publication, product publication and marketplace listing. The Jam may have a different entry path. No evidence yet of an independent binary upload or that a general marketplace listing counts as a Jam entry. Obtain written confirmation from #jam-help or info@theaudioprogrammer.com:

- Can self-built Developer ID signed/notarized AU/VST3 artifacts be attached to the Jam entry? How are they validated?
- If cloud builds are required, are AU-only or AU+VST3 CMake projects without CLAP supported? Can we control the macOS SDK/deployment target, architecture, exact CMake target and source identity?
- Can the listing provide GitHub links and a complete corresponding-source archive without restrictive licensing terms? How are supplementary signed standalone/helper downloads handled? Are external GitHub binaries permitted alongside the Jam listing?
- What Jam form, metadata, submission confirmation, listing/review timing, update policy and deadlines apply? Is a private draft or non-public rehearsal possible?

Capture dated responses and links in the evidence record (no private messages/credentials in public docs without permission). Do not make account or publishing changes to discover the answers without authorization.

## 3. WILDBAND-specific compatibility audit

Reviewed `main` at `e713ab0b352476774cbcd21f2d27593357a07376` (development source); the cloud compatibility results below are hypotheses from source/doc inspection, not tested. Do not fork the DSP or replace the existing engineering gates.

| Risk | Required evidence / mitigation |
|---|---|
| Source identity | `cmake/BuildIdentity.cmake` gets HEAD and dirty state from the source's own Git checkout; Freqlab cloud ZIP excludes .git. It would report unknown if unpacked without Git. Qualify a reviewed archive provenance contract: clean tagged export, manifest of hashes and exact source/dependency pins verified against archive and build inputs, explicit identity recorded in binary and BUILD.txt. Never fake a commit or turn off dirty/pin checks. Alternative: provider-supported Git checkout or independent artifact route. |
| Pinned dependencies | JUCE 9.0.5 (`d60b7a78030661574a615b586d9325ba7a7fa7dd`), Rings (`f4cfa7697095a28d292bff758beb51deb49b5a86`), stmlib (`e3bd7c9cc00e4364166f9905c0509b6ffd0535ec`); CMake FetchContent, submodule checkout and `cmake/PinnedCheckout.cmake` enforce pins. Verify cloud egress, Git/submodules, manifest and override; no optional private Tapestry/Rack/TALORA paths or machine-specific dependencies in release builds. Re-audit after remaining ports land. |
| Packaging/target discovery | Root CMake project declares standalone WILDBAND, AU/VST3 WILDBAND_Plugin, separate WILDBAND Room helper and test tools. Confirm the selected CMake targets and actual output paths, that AU/VST3 are correctly identified and helper/test executables do not accidentally enter the plugin download. No rename of `SwLb/Wldb`, `com.shortwavlabs.wildband.plugin`, parameter IDs or order. |
| Platform | Apple AudioToolbox decoding, CoreAudio/AVFoundation helper, Objective-C++ and macOS-only build commands. Do not request Windows. Preserve deployment target 12.0 (current code sets before project); inspect actual minimum OS and architectures on all shipped binaries, qualify supported runtimes, do not claim macOS 12 or Intel testing from headers alone. |
| Sign order | Current CMake applies ad-hoc sealing after resource copies and has a separate final standalone seal. Distribution must sign final resources and nested code with Developer ID and appropriate hardened runtime/entitlements, notarize final delivered packaging and staple where applicable. No post-signing edits that invalidate the signature. Cloud signing is a different artifact; record identity, hashes, logs, entitlements and notarization evidence, and run local signature and Gatekeeper checks. |
| EARSHOT helper | Today WILDBAND Room.app is a sibling of the standalone, with separate bundle identity/microphone consent; nesting previously broke attribution. Keep separate identity, explicit permission and optional core use. Qualify the future plugin/helper topology and installer/update/uninstall path; if Freqlab cannot deliver helpers, use a separately approved signed GitHub supplemental installer/download if organizers permit. No hidden helper, mandatory marketplace account or new permission to play core features. |
| Upload scope | Docs say cloud ZIP excludes build outputs, .git, caches, agent directories and .env by default; free limit 100 MB. Measure a minimal tracked-source export; exclude auditions, rendered audio, backups, logs, private agent state, local projects, credentials and unrelated large artifacts. Include every actual source/asset/licence dependency. Inspect actual staged manifest/size before transfer; keep one canonical checkout, no duplicate worktrees or persistent clones. |
| Validation | Freqlab Standard uses pluginval (AU/VST3), clap-validator (only if CLAP offered). Standard settings fixed; warnings can pass marketplace but not automatically our gates. Never skip Standard on deliverable. AU validation may temporarily install/remove the same codes: use an authorized isolated test environment or verified backup/rollback, do not change IDs or overwrite installed candidate. |
| Live sources | Validator scan/instantiate/restore/offline must not authorize radio or request permissions; explicit RECEIVE, PANIC and recovery must still pass. Standard may see a silent instrument by design; use controlled local stream and existing positive/negative controls for actual behavior. No validation-only product behavior or hidden bypass. Real-time recording in Logic and Live, P2 latency and RP-21 exit gates stay required. |
| AGPL and source | No Freqlab licensing SDK/DRM, telemetry or extra restrictions. Check exact marketplace terms, downloads and source availability against [LICENSING.md](LICENSING.md); preserve notices and all corresponding source for exact shipped configuration. Stop for owner/legal review if a conflict cannot be resolved. |

## 4. Owner setup and build rehearsal

Owner only: verify existing Apple Developer Program membership, valid Developer ID Application certificate and notarization access (Developer ID Installer if PKG used). Do not purchase another membership if already active. If cloud route required, follow Freqlab's signing guide: create appropriate App Store Connect Team Key, enter credentials through official Creator UI, create/upload Developer ID certificate using its request. Verify status and permissions; no keys, passwords, .p8, certificates with private keys, environment secrets or notarization credentials in Git, agent prompts, evidence or build ZIP. Owner authorizes credential transfer and any paid credits separately. Apple membership is listed as $99/year in the guide; verify current account/cost, no Windows signing expense planned.

### FQ-0 / FQ-1 — December feasibility (proposed target December 10)

- [ ] FQ-0: verify registration, Jam entry procedure, independent artifact vs cloud route, terms, free listing and supplemental helper/source delivery with organizer. Record unresolved questions as open with owner and next action.
- [ ] FQ-1: after PANIC candidate acceptance, select a reviewed pinned development baseline. Test minimal source export and identity/dependency/format discovery on chosen route. Local clean build and Standard validation before consuming any credit. Obtain authorization for cloud transfer, signing and any install.
- [ ] If cloud needed, one authorized macOS-only rehearsal, AU+VST3 if supported, No Licensing, validation enabled. Capture input manifest/hash, platform/format, toolchain, pin verification, build ID, output identities, signed/notarized flags, Standard results, download/install and local host checks. Use private/draft status; no listing, public upload or Jam entry.
- [ ] Exit: credible proven route to a qualified contest plugin; open issues have owner, mitigation and review date. A rehearsal is not release qualification. If direct upload confirmation is delayed, proceed with authorized cloud feasibility rather than wait until January.

### FQ-2 — December 24 checkpoint; January 14 freeze

Reconcile routing/output changes, packaging needs for WORLD sources/helper, minimum OS/architecture and updated corresponding-source manifest. Validate actual current AU/VST3 (including fixes), resolve any cloud/build compatibility gaps in reviewed PRs. Before Jan 14 freeze settle the release route, credentials, validation settings, helper delivery and listing checklist. Raise blockers promptly; preserve feature-development schedule, no broad marketplace refactor. A missing optional format cannot jeopardize the qualifying plugin; any scope change needs owner approval.

## 5. P7/P8 release runbook (January 21–24 target)

- [ ] Clean tagged source, approved SemVer/release notes; record exact build commands, source and dependency manifests, architecture, deployment target and bundle IDs. Include complete source archive and notices as required by LICENSING.md. Public source link points at the actual shipped tag.
- [ ] Build through qualified route; if cloud output differs from local candidate, it is a new candidate. Independently verify downloaded AU/VST3 (and standalone/helper if included) identities, checksums, signatures, notarization and package contents. Qualify exact downloadable artifacts, not only local ad-hoc development build. Keep rollback assets.
- [ ] Run Shortwav Labs release gates (strict auval, applicable pluginval, real Logic/Live, state, MIDI, transport, offline status/recovery, real-time recordings, PANIC, permissions, RP-21 and latency gates). Pass Standard with recorded settings/results; disclose warnings and adjudicate against local requirements. Clean-machine install/discovery/update/uninstall and optional helper tests. No public release of a failed format.
- [ ] Prepare Distro draft: product name, instrument/category/description, icon, banner, at least one gallery image, release notes, platform/architecture/minimum OS/support links, licence/source links and supplemental source/field-guide downloads where supported. Use original or cleared visuals/audio/fonts and production UI only after control-contract review. Free price, no licensing enforcement. Confirm trader/profile setting with owner.
- [ ] Complete <=3 min demo on YouTube/Vimeo with qualified plugin in DAW, original/cleared audio (including any broadcast) and images; note reused DSP/frameworks/assets and AI assistance accurately. Verify demo/source URLs from outside signed-in account.
- [ ] Obtain explicit owner publication authorization naming exact release candidate, tag, manifest and platform/format. Normal Distro sequence: link build to draft release; publish release; publish product; submit listing. Follow actual Jam instructions for its specific page/form; do not assume ordinary listing is sufficient. Listing may go live immediately and notify followers; do not use Publish/Submit as a rehearsal.
- [ ] FQ-3 exit: confirmed Jam entry by deadline, free download, matching source tag and video links, downloadable binary verified with clean recipient account/environment, confirmation/entry URL and timestamp retained. Keep GitHub Release/source archives synchronized with actual distributed versions; GitHub-only release is insufficient.
- [ ] Jan 25–31 reserved for submission contingency; aim to complete entry by Jan 24 if portal allows. Follow updates/moderation and preserve exact submitted version; post-deadline fixes may not count. If broken, use approved yank/withdraw procedure and organizer guidance, not silent artifact replacement.

## 6. References and limits

Official sources consulted 2026-12-01; recheck before actual submission. General Distro instructions are not a guarantee of Jam-specific behavior.

- [Plugin Jam rules](https://www.theaudioprogrammer.com/events/plugin-jam-rules) and [event FAQ](https://www.theaudioprogrammer.com/events/plugin-jam)
- [Freqlab Express](https://docs.freqlab.co/express/), [existing project import](https://docs.freqlab.co/guides/bring-an-existing-project/), [cloud builds](https://docs.freqlab.co/studio/cloud-builds/), [signing](https://docs.freqlab.co/guides/get-your-plugin-signed/), [Standard](https://docs.freqlab.co/studio/freqlab-standard/)
- [Release guide](https://docs.freqlab.co/guides/release-on-freqlab/), [release files and versions](https://docs.freqlab.co/distro/releases-and-versions/), [product requirements](https://docs.freqlab.co/distro/publish-a-product/), [listing and review](https://docs.freqlab.co/distro/list-on-freqlab/)
- [Creator](https://creator.freqlab.co), [Distro](https://distro.freqlab.co), [Freqlab marketplace](https://freqlab.co)

No portal or Discord access was used, no signing or cloud account verified, no build run, no listing created. FQ-0 through FQ-3 remain open. Keep source, artifacts and credentials under owner control. Record later evidence and decisions in reviewed PRs, and contribute reusable packaging/marketplace lessons to the post-project skills retrospective.
