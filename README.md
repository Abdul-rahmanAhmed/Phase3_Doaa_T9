# Erkenly – Smart Campus Parking & Permit Management System

Phase 3 code prototype of the Software Engineering course project (Team T9).
It implements the Phase 1 requirements and the Phase 2 models (class diagram,
use cases, sequence, activity and state diagrams) as a **C++17 desktop
application with a Qt 6 graphical interface**, structured as **Model–View–Controller**,
plus an **Android mobile app** (Qt Quick) that works with the desktop app over the Wi-Fi
(see [Section 3](#3-mobile-app-android)).

![Student permit screen](docs/screenshots/02-student-permit.png)

| Document | Content |
|---|---|
| [`docs/DESIGN.md`](docs/DESIGN.md) | Refined design: MVC layers, SOLID, the 28 class-diagram classes, **every extra class**, every deviation from the diagrams, decisions agreed with the project owner, requirement traceability, and **everything the prototype simplifies or leaves out** (Section 8) |
| [`docs/MANUAL_TESTS.md`](docs/MANUAL_TESTS.md) | Manual test script for every acceptance test AT-01 … AT-46 |
| `tests/` | 59 automated GoogleTest tests covering all 46 acceptance tests (Phase 3 bonus) and the mobile connection |
| `docs/screenshots/` | Screenshots of the main screens (`mobile/` = the phone app) |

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
| Mobile app (Android) | Students, faculty, staff, security officers and visitors use the system from their phone; the data stays on the PC, so a request made on a phone appears in the desktop app straight away | Section 3 |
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
* **Qt 6** (Widgets, PrintSupport, Network; Qt 6.4 or newer). Free open-source installer: <https://www.qt.io/download-qt-installer>
* GoogleTest is optional: if it is not installed, CMake downloads it automatically (needs internet on the first configure).
  Use `-DERKENLY_BUILD_TESTS=OFF` to skip the tests.

The JSON library (nlohmann/json) and the QR-code generator (Nayuki) are bundled in `third_party/`.

### Windows – ready-made program (no building)
Download **Erkenly-Windows.zip** from the repository's
[**Releases**](https://github.com/Abdul-rahmanAhmed/Phase3_Doaa_T9/releases/latest) page
(no GitHub account needed), unzip it anywhere and double-click `Erkenly.exe` – all Qt
files are included.

The newest build of every change is also on the **Actions** tab → **Windows app** → newest
run with a green tick → **erkenly-windows** under *Artifacts* (sign in to GitHub; kept for
90 days). Both are built by `.github/workflows/windows-app.yml`, which runs the automated
tests first.

The "Download ZIP" of the repository contains only source code; it has no program in it.

### Windows – Qt Creator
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
On Windows, if the executable cannot find the Qt DLLs, run Qt's deployment tool once
(run it again after updating: the app now also uses `Qt6Network.dll` for the phone connection):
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
(or run `build/erkenly_tests` directly). Expected result: `100% tests passed, 0 tests failed out of 59`.

### Data
On first start the application creates a `data` folder next to the executable
with demo data, one JSON file per entity type (`users.json`, `vehicles.json`,
`permits.json`, `zones.json`, …) plus the uploaded documents and evidence photos.
Use **File › Reset demo data** to start over, or `--data <folder>` to use another folder.

---

## 3. Mobile app (Android)

The phone app is for **students, faculty, staff, security officers and visitors**.
Administrators and university management keep using the desktop app.

**How it works.** The desktop app on the PC is the server: it keeps all the data and
answers the phones over the Wi-Fi. The phone app keeps no data of its own, so
everything done on a phone (a vehicle request, a reservation, a paid fine, a logged
violation) is on the PC immediately and the administrator sees it there. A phone can
only work while the Erkenly desktop app is running and the phone is on the same Wi-Fi.
The connection is plain HTTP (not encrypted, see NFR-05 in `docs/DESIGN.md`), so use it
on a Wi-Fi you trust, such as a home network or your phone's hotspot.

| Who | What the phone app offers |
|---|---|
| Student / Faculty / Staff | Log in, create and verify an account, reset the password · digital permit with full-screen QR pass · live zone availability, campus map and directions · reserve / cancel a space · fines with the evidence photo, pay one or more fines · register a vehicle (attach the license from the phone) and pay the fee · edit vehicle model / colour · notifications |
| Security officer | Verify a permit (RFID number or QR text) · look up a plate · log a violation with a photo from the phone · record a visitor at the gate · see and acknowledge security alerts |
| Visitor (no account) | Request a temporary parking pass · show the issued QR pass |

The simulated payment gateway response is chosen on the phone's payment screen,
exactly as in the desktop payment dialog. Gate scanners, sensors, the clock and the
SMS / e-mail outbox stay in the desktop **Simulator** window.

| PC: connection window | Phone: permit | Phone: parking | Phone: fines | Phone: security |
|---|---|---|---|---|
| ![](docs/screenshots/mobile/00-pc-connection-window.png) | ![](docs/screenshots/mobile/03-permit.png) | ![](docs/screenshots/mobile/04-parking.png) | ![](docs/screenshots/mobile/07-fines-evidence.png) | ![](docs/screenshots/mobile/12-security-violation.png) |

### Connecting a phone
1. On the PC start Erkenly and press **Mobile** (header) → **Turn on**. When Windows
   asks whether to allow Erkenly on the network, allow it on **private networks**.
2. The window shows the **PC address** (e.g. `http://192.168.1.20:8765`) and a
   6-digit **pairing code**.
3. On the phone open Erkenly, type the address (just `192.168.1.20` is enough) and
   the code, press **Connect**, then log in with a demo account (Section 4).

The phone remembers the PC. **New pairing code** in the PC window disconnects all
phones (they have to pair again). The connection setting is remembered, so the server
starts by itself the next time the desktop app opens.

### Getting the Android app (APK) without building it
1. Download **Erkenly-Android.apk** from the repository's
   [**Releases**](https://github.com/Abdul-rahmanAhmed/Phase3_Doaa_T9/releases/latest) page
   (no GitHub account needed). The newest build of every change is also on the **Actions**
   tab → **Android APK** → newest green run → **erkenly-android-apk** (sign in; kept for 90 days).
2. Copy the `.apk` to the phone and open it; allow *Install unknown apps* when asked.
   Android may warn that the app is from an unknown developer – it is the debug-signed
   demo build, choose to install anyway.

**Publishing a new release:** Actions tab → **Release** → *Run workflow*, enter a new
version such as `v1.1`. It builds both programs, runs the tests and attaches the files
to a new release (`.github/workflows/release.yml`).

### Building the Android app from the command line (no Qt Creator)
One-time setup on Windows (paths match an installation in `F:\Qt`; adapt them if yours differ):

1. **Qt for Android** – run `F:\Qt\MaintenanceTool.exe` → *Add or remove components* →
   *Qt 6.10.0* (the version installed on the team PC) → tick **Android** (the `arm64-v8a` build is the one modern phones need).
2. **JDK 17** – install e.g. Eclipse Temurin 17 and set `JAVA_HOME` to its folder.
3. **Android SDK + NDK** – download the *Android command-line tools* from
   <https://developer.android.com/studio#command-tools>, unzip them to
   `C:\Android\sdk\cmdline-tools\latest`, then in a Command Prompt:
   ```bash
   C:\Android\sdk\cmdline-tools\latest\bin\sdkmanager --sdk_root=C:\Android\sdk "platform-tools" "platforms;android-35" "build-tools;35.0.0" "ndk;27.2.12479018"
   ```
   ```bash
   C:\Android\sdk\cmdline-tools\latest\bin\sdkmanager --sdk_root=C:\Android\sdk --licenses
   ```
   The exact SDK platform and NDK versions each Qt release expects are listed on
   <https://doc.qt.io/qt-6/android-getting-started.html> – if the page names different
   versions for your Qt version, install those instead (and use that NDK folder below).

Build the APK (Command Prompt, in the repository folder):
```bash
set PATH=F:\Qt\Tools\CMake_64\bin;F:\Qt\Tools\Ninja;%PATH%
```
```bash
F:\Qt\6.10.0\android_arm64_v8a\bin\qt-cmake.bat -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQT_HOST_PATH=F:\Qt\6.10.0\mingw_64 -DANDROID_SDK_ROOT=C:\Android\sdk -DANDROID_NDK_ROOT=C:\Android\sdk\ndk\27.2.12479018
```
```bash
cmake --build build-android --target apk
```
For Android the build contains only the phone app (the desktop app and the tests are
switched off automatically). A *Debug* build gives an APK that is signed with the
debug key, so it can be installed directly. Find it with:
```bash
dir /s /b build-android\*.apk
```
Install it either by copying the `.apk` to the phone and opening it (allow *Install
unknown apps* when asked), or over USB with *USB debugging* switched on in the phone's
developer options:
```bash
C:\Android\sdk\platform-tools\adb install -r <path-to-the-apk>
```

**Trying the phone app on the PC (optional).** `-DERKENLY_BUILD_MOBILE=ON` in the normal
desktop configure step also builds `ErkenlyMobile`, a phone-sized window of the same app;
connect it to `127.0.0.1`. On Windows deploy it with
`windeployqt --qmldir src/mobile/qml build/ErkenlyMobile.exe`.

### If the phone cannot connect
* The PC window must say **ON**, and the desktop app must stay open.
* Phone and PC must be on the **same Wi-Fi**. Guest / campus networks often block
  traffic between devices; a home router or the phone's own hotspot (connect the PC to
  it) works.
* Windows Firewall: *Windows Security → Firewall & network protection → Allow an app
  through firewall* → tick Erkenly for *Private*.
* The PC's address can change after a restart – check the PC window and use
  *Connect to a different PC* on the phone's login screen.

---

## 4. Demo accounts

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

## 5. Business rules (assumptions agreed with the project owner)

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

## 6. Project structure

```
src/
  model/          Model: the 28 class-diagram classes + ParkingSystem (model root)
    support/      Clock, ParkingRules, PasswordHasher, UniversityDirectory, ...
  persistence/    IDataStore, JsonDataStore, SeedData
  controller/     ApplicationController + one controller per feature area
  view/           Qt widgets (MainWindow, LoginView, CampusUserView, AdminView, ...)
  network/        MobileServer: the PC side of the phone connection (Wi-Fi)
  mobile/         Android app: ApiClient, QrImageProvider, qml/ screens (Qt Quick)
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
