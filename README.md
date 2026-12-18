# Erkenly – Smart Campus Parking & Permit Management System

Phase 3 code prototype of the Software Engineering course project (Team T9).
It implements the Phase 1 requirements and the Phase 2 models (class diagram,
use cases, sequence, activity and state diagrams) as a **C++17 desktop
application with a Qt 6 graphical interface**, structured as **Model–View–Controller**.

![Student permit screen](docs/screenshots/02-student-permit.png)

| Document | Content |
|---|---|
| [`docs/DESIGN.md`](docs/DESIGN.md) | Refined design: MVC layers, SOLID, the 28 class-diagram classes, **every extra class**, every deviation from the diagrams, decisions agreed with the project owner, requirement traceability |
| [`docs/MANUAL_TESTS.md`](docs/MANUAL_TESTS.md) | Manual test script for every acceptance test AT-01 … AT-46 |
| `tests/` | 53 automated GoogleTest tests covering all 46 acceptance tests (Phase 3 bonus) |
| `docs/screenshots/` | Screenshots of the main screens |

---

## Team

This is a GitHub repository for the Cairo University Fundamentals of Software Engineering course, made by:

| Name | ID |
|---|---|
| Abdulrahman Ahmed (team leader) | 20256095 |
| Ziad Reda | 20256077 |
| Youssef El-Maghraby | 20256050 |
| Mazen Abdelkhalek | 20256072 |
| Omar Ashraf | 20256013 |

---

## 1. Features

| Area | What you can do | Requirements |
|---|---|---|
| Accounts | Register with university ID + e-mail (checked against the university directory), e-mailed verification code, log in / out, 15-minute lock after 5 failed attempts, password reset | FR-01 … FR-06 |
| Vehicles | Register plate, make, model, colour + license document (PDF/JPG/PNG ≤ 5 MB); duplicate-plate and per-category limit checks; pay the category fee online | FR-07 … FR-12 |
| Permits | Admin approves/rejects; one permit per user linked to the RFID card with a unique, signed QR code; display / print / save / share the QR pass | FR-13 … FR-15 |
| Gates | Verify by RFID **or** QR (same permit record), validity and category checks, entry/exit logging, occupancy updates, anti-passback, manual override | FR-16 … FR-20 |
| Availability & map | Real-time counts from sensors and gates, "status delayed" when a sensor is offline, zones filtered by category, campus map, navigation only to permitted zones, teaching-staff zones | FR-21 … FR-25 |
| Reservations | Reserve a space (or auto-assign), permit / overdue-fine / availability checks, no double booking, confirmation code, automatic release after the 20-minute grace period | FR-26 … FR-30 |
| Visitors | Online or at-gate requests, admin issues a time-bound visitor QR pass after zone/capacity checks, SMS to the visitor, "show my pass" without an account | FR-31 … FR-35 |
| Enforcement | Security logs violations with photo evidence, fine calculated (Unpaid), owner notified by SMS + portal, users view evidence and pay one or more fines, overdue fines suspend the permit until paid | FR-36 … FR-42 |
| Alerts | Repeated failed scans, expired/revoked permit use, safety hazards, blacklisted / repeat offenders, unregistered vehicles | FR-43, FR-44 |
| Administration & reports | Manage users, vehicles (blacklist), permits (revoke / reactivate / renew), zones (capacity, categories, reservations), usage / violation / peak-demand reports; university management sign-in | FR-45, FR-46 |

External hardware and services (RFID/QR readers, gates, parking sensors, payment
gateway, SMS/e-mail, university directory) are out of scope, so the app includes a
**Simulator** window (header button) that stands in for them – scan credentials at
any gate, switch sensors on/off, move the clock forward, choose the payment
gateway's response, and read every SMS/e-mail the system sent (including
verification codes).

---

## 2. Building and running

### Requirements
* A C++17 compiler (MSVC 2019+, GCC 9+, Clang 10+)
* CMake ≥ 3.21
* **Qt 6** (Widgets + PrintSupport; Qt 6.2 or newer). Free open-source installer: <https://www.qt.io/download-qt-installer>
* GoogleTest is optional: if it is not installed, CMake downloads it automatically (needs internet on the first configure).
  Use `-DERKENLY_BUILD_TESTS=OFF` to skip the tests.

The JSON library (nlohmann/json) and the QR-code generator (Nayuki) are bundled in `third_party/`.

### Windows – Qt Creator (easiest)
1. Install Qt 6 with the Qt Online Installer (select a *MSVC* or *MinGW* kit and *Qt Creator*).
2. Qt Creator → **File › Open File or Project…** → choose `CMakeLists.txt`.
3. Select the kit, then press **Run** (green arrow).

### Windows / Linux / macOS – command line
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<path-to-Qt>/6.x.x/<compiler>
```
```bash
cmake --build build --config Release
```
Run the application (`build/Erkenly`, or `build\Release\Erkenly.exe` with Visual Studio).
On Windows, if the executable cannot find the Qt DLLs, run Qt's deployment tool once:
```bash
<path-to-Qt>/6.x.x/<compiler>/bin/windeployqt build/Release/Erkenly.exe
```

On Ubuntu/Debian the dependencies can be installed with:
```bash
sudo apt install build-essential cmake qt6-base-dev libgl1-mesa-dev libgtest-dev
```

### Running the automated tests
```bash
ctest --test-dir build --output-on-failure
```
(or run `build/erkenly_tests` directly). Expected result: `100% tests passed, 0 tests failed out of 53`.

### Data
On first start the application creates a `data` folder next to the executable
with demo data, one JSON file per entity type (`users.json`, `vehicles.json`,
`permits.json`, `zones.json`, …) plus the uploaded documents and evidence photos.
Use **File › Reset demo data** to start over, or `--data <folder>` to use another folder.

---

## 3. Demo accounts

| Role | Sign in with | Password |
|---|---|---|
| Student (has an approved vehicle `ABC 123`, permit, one unpaid fine) | `ahmed.hassan@cu.edu.eg` | `Student@123` |
| Student (no vehicle yet) | `mariam.adel@cu.edu.eg` | `Student@123` |
| Faculty / teaching staff (vehicle `XYZ 789`) | `sara.nabil@cu.edu.eg` | `Faculty@123` |
| Staff (vehicle `STF 555` waiting for approval) | `hany.mostafa@cu.edu.eg` | `Staff@123` |
| Parking administrator | `admin@cu.edu.eg` | `Admin@123` |
| Security officer | `security@cu.edu.eg` | `Security@123` |
| University management (tab "University management") | `MGR-001` | `Manager@123` |

Not yet registered – use them to try **Create account**:
`20230003` / `omar.khaled@cu.edu.eg` (Student), `F1002` / `youssef.ali@cu.edu.eg` (Faculty – teaching assistant),
`S5002` / `nour.samir@cu.edu.eg` (Staff). The verification code appears in **Simulator › SMS / e-mail outbox**.

RFID cards: Ahmed `RFID-1001`, Sara `RFID-2001`, Hany `RFID-3001`. Gates: `G-A1` (students), `G-B1` (teaching staff),
`G-C1` (staff), `G-D1` (overflow), `G-V1` (visitors). A pending online visitor request (`VP-0001`, Khaled Ibrahim) is waiting for the admin.

---

## 4. Business rules (assumptions agreed with the project owner)

The Phase 1/2 documents do not give these values; they were confirmed before
implementation and all live in `src/model/support/ParkingRules.*`.

| Rule | Value |
|---|---|
| Registration / permit fee (FR-10) | Student 300 EGP, Faculty 200 EGP, Staff 250 EGP |
| Maximum vehicles (FR-09) | Student 1, Faculty 3, Staff 2 |
| Permit validity | 365 days; **one permit per user**, shared by all of the user's approved vehicles |
| Fines (FR-39) | Unauthorized Zone 200, Expired Permit 150, No Permit 250, Blocking Lane 300 EGP (Blocking Lane = safety hazard) |
| Fine due date | 14 days; an **overdue** fine suspends the permit (gate denies entry) and blocks reservations until paid |
| Repeat offender (FR-44) | a plate with 3 or more violations |
| Unregistered plate | violation logged with photo + security alert, no fine (no owner to bill) |
| Reservations | start within the next 24 h, last ≤ 12 h, arrival up to 15 min early, released 20 min after the start if nobody arrives |
| Login lock (FR-04) | 5 consecutive failures → locked 15 minutes, user notified |
| Gate verifier alert (FR-43) | 3 consecutive failed scans |
| Payment retries (SD-02) | at most 3 gateway attempts; after a timeout the original transaction is queried before retrying |
| Registration document | PDF, JPG or PNG, at most 5 MB |
| Zone status | "Nearly Full" at ≥ 80 % used, "Full" when no space is free |
| Password | at least 8 characters with a letter and a digit |
| Visitor capacity | overlapping visitor passes for a zone cannot exceed the zone's capacity |
| Rejected registration | fee not refunded; a corrected resubmission pays again (state diagram) |
| Anti-passback | a permit already inside a zone must exit before entering again |
| Roles | professors and teaching assistants register as **Faculty** (= "verified teaching staff", FR-25); university management signs in separately |

---

## 5. Project structure

```
src/
  model/          Model: the 28 class-diagram classes + ParkingSystem (model root)
    support/      Clock, ParkingRules, PasswordHasher, UniversityDirectory, ...
  persistence/    IDataStore, JsonDataStore, SeedData
  controller/     ApplicationController + one controller per feature area
  view/           Qt widgets (MainWindow, LoginView, CampusUserView, AdminView, ...)
  main.cpp
tests/            GoogleTest acceptance tests (AT-01 ... AT-46)
third_party/      nlohmann/json (MIT), Nayuki QR Code generator (MIT)
docs/             DESIGN.md, MANUAL_TESTS.md, screenshots
```

| Login | Campus map & navigation |
|---|---|
| ![](docs/screenshots/01-login.png) | ![](docs/screenshots/03-map-navigation.png) |
| **Administrator – registration requests** | **Security – log a violation** |
| ![](docs/screenshots/05-admin-requests.png) | ![](docs/screenshots/07-security-violation.png) |
| **University management – reports** | **Simulator – gate scanner** |
| ![](docs/screenshots/08-manager-reports.png) | ![](docs/screenshots/09-simulator-gate.png) |
