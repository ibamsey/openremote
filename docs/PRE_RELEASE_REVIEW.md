# Pre-Release Review - OpenRemote

**Date:** 2026-02-06  
**Status:** Pre-publication checklist

## Critical Security Issues

### 1. Hardcoded Default Password ⚠️ **HIGH PRIORITY**

**Location:** `include/config.h` line 31
```cpp
#define WIFI_PASSWORD "12345678"
```

**Issue:** Default password is hardcoded and weak. This is a security risk if users don't change it.

**Recommendation:**
- Add clear warning comments that this MUST be changed
- Consider using a more secure default or requiring explicit configuration
- Add to README installation instructions to change password

**Action Required:** Add warning comments and update README

---

### 2. Hardcoded Password in OpenPlotter Scripts

**Location:** `openplotter/esp32-ap-config.sh` line 55

**Issue:** Script contains default password "12345678"

**Recommendation:**
- Document that this is an example/default
- Add parameter support or clear documentation
- Consider making it configurable

**Action Required:** Document in script comments and README

---

## Legal Issues

### 3. LICENSE File Copyright Notice

**Location:** `LICENSE` line 4
```
Copyright (C) 2026 OpenRemote Contributors
```

**Issue:** Inconsistent with source file headers which say "Copyright (C) 2026 Ian Bamsey"

**Recommendation:**
- Update LICENSE to match source files: "Copyright (C) 2026 Ian Bamsey"
- Or use "Copyright (C) 2026 Ian Bamsey and contributors" if you want to allow future contributors

**Action Required:** Update LICENSE file

---

### 4. Third-Party License Attribution

**Issue:** No explicit attribution for third-party libraries (LVGL, GxEPD2, ArduinoJson)

**Recommendation:**
- Add a `THIRD_PARTY_LICENSES.md` or section in README
- Document license compatibility (all appear to be permissive/open source)
- LVGL: MIT License
- GxEPD2: LGPL-2.1
- ArduinoJson: MIT License

**Action Required:** Add third-party license documentation

---

## Usability Issues

### 5. Placeholder URLs

**Locations:**
- `README.md` line 35: `<repository-url>`
- `README.md` line 144: `https://github.com/...`
- `openplotter/openplotter-boot.service` line 3: `https://github.com/your-repo/OpenRemote`

**Issue:** Placeholders will confuse users and look unprofessional

**Recommendation:**
- Replace with actual repository URL once created
- Or use generic format: `https://github.com/username/openremote`

**Action Required:** Update all placeholder URLs

---

### 6. Repository Name Inconsistency

**Location:** `README.md` line 36
```bash
cd TikiRemote
```

**Issue:** README references "TikiRemote" but project is "OpenRemote". Folder name may differ.

**Recommendation:**
- Update to match actual repository/folder name
- Or use generic: `cd openremote` (lowercase, common convention)

**Action Required:** Update README installation instructions

---

### 7. Missing Contributing Guidelines

**Issue:** No `CONTRIBUTING.md` file

**Recommendation:**
- Create `CONTRIBUTING.md` with:
  - How to submit issues
  - How to submit pull requests
  - Code style requirements (link to coding standards)
  - Testing requirements
  - Commit message format

**Action Required:** Create CONTRIBUTING.md

---

### 8. Missing Changelog

**Issue:** No `CHANGELOG.md` or version history

**Recommendation:**
- Create `CHANGELOG.md` following [Keep a Changelog](https://keepachangelog.com/) format
- Document major versions and changes
- Link from README

**Action Required:** Create CHANGELOG.md

---

### 9. Missing GitHub Templates

**Issue:** No `.github/` folder with issue/PR templates

**Recommendation:**
- Create `.github/ISSUE_TEMPLATE/` for bug reports and feature requests
- Create `.github/pull_request_template.md`
- Improves issue quality and reduces maintenance burden

**Action Required:** Create GitHub templates (optional but recommended)

---

## Technical Issues

### 10. Outdated Comment in platformio.ini

**Location:** `platformio.ini` line 4
```
; Phase 6: Marine Instrument UI
```

**Issue:** Comment references Phase 6, but project is at Phase 7+

**Recommendation:**
- Update comment to reflect current state
- Or remove phase-specific comments (phases are development history)

**Action Required:** Update or remove outdated comment

---

### 11. Empty Directories

**Location:** `scripts/` directory is empty

**Issue:** Empty directory adds no value

**Recommendation:**
- Remove empty directory
- Or add a `.gitkeep` file with explanation if directory is for future use

**Action Required:** Remove or document empty directory

---

### 12. Duplicate Image File

**Location:** `openremote.jpg` in root directory

**Issue:** Image exists in both root and `docs/hardware/`

**Recommendation:**
- Remove root copy (already identified earlier)
- Ensure all references point to `docs/hardware/openremote.jpg`

**Action Required:** Delete root `openremote.jpg`

---

### 13. Configuration File Security Warning

**Location:** `include/config.h`

**Issue:** No clear warning that users MUST change default credentials

**Recommendation:**
- Add prominent warning comment at top of WiFi configuration section
- Example:
  ```cpp
  // ⚠️ SECURITY WARNING: Change default password before deployment!
  // Default password "12345678" is for development only.
  ```

**Action Required:** Add security warning comments

---

## Documentation Issues

### 14. Missing Installation Prerequisites

**Location:** `README.md` Prerequisites section

**Issue:** Doesn't mention EEZ Studio requirement for UI development

**Recommendation:**
- Add EEZ Studio to prerequisites (or note it's optional for UI editing)
- Clarify what's needed for building vs. UI editing

**Action Required:** Update prerequisites section

---

### 15. Missing Troubleshooting Section

**Issue:** No troubleshooting guide in README

**Recommendation:**
- Add troubleshooting section with common issues
- Link to detailed guides (WiFi, datetime, etc.)
- Common issues: WiFi connection failures, display not updating, SignalK not connecting

**Action Required:** Add troubleshooting section to README

---

## Code Quality

### 16. TODO Comments in Phase Plans

**Location:** `docs/plans/phase3_app_structure.md`, `phase4_display_integration.md`

**Issue:** Contains TODO comments that may confuse readers

**Recommendation:**
- These are historical documents, so TODOs are fine
- Consider adding note that these are historical development plans

**Action Required:** Optional - add note that phase plans are historical

---

## Summary of Required Actions

### Critical (Must Fix Before Release):
1. ✅ Add security warnings to `config.h` about default password
2. ✅ Update LICENSE copyright to match source files
3. ✅ Replace all placeholder URLs with actual repository URL
4. ✅ Fix repository name in README installation instructions
5. ✅ Remove duplicate `openremote.jpg` from root
6. ✅ Remove or document empty `scripts/` directory

### Important (Should Fix):
7. ✅ Create `CONTRIBUTING.md`
8. ✅ Create `CHANGELOG.md`
9. ✅ Add third-party license attribution
10. ✅ Update `platformio.ini` comment
11. ✅ Add troubleshooting section to README

### Nice to Have (Optional):
12. ✅ Create GitHub issue/PR templates
13. ✅ Add note about phase plans being historical

---

## Pre-Release Checklist

- [ ] All security warnings added
- [ ] All placeholder URLs replaced
- [ ] LICENSE file updated
- [ ] CONTRIBUTING.md created
- [ ] CHANGELOG.md created
- [ ] Third-party licenses documented
- [ ] README reviewed and updated
- [ ] All duplicate files removed
- [ ] Empty directories handled
- [ ] Code compiles successfully
- [ ] Documentation links verified
- [ ] No hardcoded credentials (except clearly marked examples)
- [ ] Copyright notices consistent
- [ ] Repository name consistent throughout

---

## Notes

- Copyright holder name "Ian Bamsey" appears in all source files - this is correct
- GPL v3.0 license is appropriate for open source project
- Documentation is comprehensive and well-organized
- Code quality is good with consistent headers
- Project structure is clear and logical
