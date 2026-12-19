# Erkenly – Refined Design (Phase 3)

This document explains how the Phase 2 models were turned into code: the MVC
architecture, how SOLID was applied, how every class of the class diagram is
implemented, **which extra classes were needed**, every place where the code
differs from a diagram (and why), the decisions agreed with the project owner,
and requirement → code → test traceability.

---

## 1. Architecture (MVC)

```
            +---------------------------- View (Qt 6 Widgets) ----------------------------+
            | MainWindow, LoginView, CampusUserView, AdminView, SecurityView, ManagerView, |
            | SimulatorWindow, RegisterVehicleDialog, PaymentDialog, QrPassDialog, ...     |
            +---------------------------------------+--------------------------------------+
                         user actions |                         ^ "model changed" (refresh)
                                      v                         |
            +------------------------- Controller (plain C++17) ------------------------+
            | ApplicationController -> AuthController, VehicleController,                |
            | ParkingController, EnforcementController, VisitorController,               |
            | AdminController, ReportController, SimulationController                    |
            +---------------------------------------+------------------------------------+
                                                    | calls the domain operations
                                                    v
            +------------------------------ Model (plain C++17) -------------------------+
            | ParkingSystem (model root) + the 28 classes of the Phase 2 class diagram    |
            +---------------------------------------+------------------------------------+
                                                    | IDataStore (interface)
                                                    v
                                      JsonDataStore  ->  data/*.json
```

* **Model** (`src/model`) contains the classes of the class diagram. They hold the
  business rules (validation, state transitions, fee and fine calculation, access
  decisions). The model does not depend on Qt or on the persistence format.
* **Controller** (`src/controller`) – one controller per use-case area. It checks the
  session/role (NFR-03, NFR-04), calls the domain operations, translates domain
  errors into `OpResult` messages, saves the data (`commit`) and notifies the view.
  Controllers do not depend on Qt either, so the automated tests drive the exact
  same code paths as the GUI.
* **View** (`src/view`) – Qt widgets only: forms, tables, the campus map, QR
  rendering, dialogs. Views never change model objects directly; they call controllers.
* **Persistence** (`src/persistence`) – `IDataStore` interface with the
  `JsonDataStore` implementation (one JSON file per entity type).

### 1.1 Mobile app: the same MVC, split over the Wi-Fi
The Android app (Section 3 of the README) adds a second set of views. The decision
agreed with the project owner was **"the PC is the Wi-Fi server"**: the desktop app
keeps the only copy of the data, and the phone is a thin client. No business rule is
duplicated on the phone – every request ends in the same controllers and model.

```
   PHONE (Android, Qt Quick)                         PC (Erkenly desktop app)
 +---------------------------+   HTTP + JSON   +--------------------------------------+
 | View: QML screens         |    over Wi-Fi   | MobileServer (QTcpServer, port 8765)  |
 |  CampusHome, SecurityHome,| ------------->  |   | ApiRequest            ^ ApiResponse |
 |  PaymentPage, ...         |                 |   v                       |             |
 | Controller: ApiClient     | <-------------  | ApiRouter: one session per paired     |
 |  (QNetworkAccessManager)  |                 |  phone = its own AuthController,      |
 +---------------------------+                 |  VehicleController, ParkingController,|
                                               |  EnforcementController,               |
                                               |  VisitorController                    |
                                               |   | (same ControllerContext)          |
                                               |   v                                   |
                                               | Model: ParkingSystem + 28 classes     |
                                               |   -> JsonDataStore -> data/*.json      |
                                               +--------------------------------------+
```

* **Pairing.** The PC shows a 6-digit code; `POST /api/pair` with that code returns a
  random 128-bit token that the phone sends with every request (`X-Erkenly-Token`).
  A new code disconnects every phone. Unknown tokens get HTTP 401, which makes the
  phone ask to pair again.
* **Separate log-ins.** Each paired phone has its own controller set, so a student on
  a phone and the administrator on the PC are logged in at the same time, each with
  their own session and role checks (NFR-03, NFR-04). Every change is saved through
  `ControllerContext::commit`, which also refreshes the desktop window.
* **Roles.** Campus users, security officers and visitors (no log-in). Administrator
  and management log-ins are refused on the phone (they use the desktop app).
* **Files.** Vehicle licenses and violation photos are sent as base64 in the JSON
  body (at most 8 MB on the phone, 12 MB per request on the PC), stored in a
  temporary file and imported by the same controller code as on the desktop.
  Evidence photos are only served for the logged-in user's own fines (FR-41).
* `ApiRouter` is plain C++ (no Qt), so `tests/MobileApiTests.cpp` drives it directly.

| Endpoint group | Calls (all JSON) | Controller used |
|---|---|---|
| Connection | `GET /api/ping`, `POST /api/pair`, `GET /api/meta` | – |
| Accounts | `POST /api/login, /logout, /register, /verify, /resend, /reset/request, /reset/confirm`, `GET /api/me`, `GET /api/notifications`, `POST /api/notifications/read` | `AuthController` |
| Vehicles | `GET /api/vehicles`, `POST /api/vehicles/start, /pay, /cancel, /update` | `VehicleController` |
| Parking | `GET /api/zones, /spaces, /reservations`, `POST /api/navigate, /reservations, /reservations/cancel` | `ParkingController` |
| Fines | `GET /api/fines, /evidence`, `POST /api/fines/pay` | `EnforcementController` |
| Visitors | `POST /api/visitor/request, /visitor/passes` | `VisitorController` |
| Security | `POST /api/security/scan, /violation, /visitor, /alerts/ack`, `GET /api/security/lookup, /alerts` | `EnforcementController`, `VisitorController` |

### How the domain reaches system-wide data
Several class-diagram operations need system-wide look-ups but have no parameter
for them (e.g. `User::viewParkingMap()`, `Administrator::approveVehicleRequest(requestId)`,
`AccessLog::getEventsByPeriod(start, end)`). The extra class **`ParkingSystem`**
is the aggregate root that owns every entity; the application (or a test fixture)
binds it once (`ParkingSystem::bind`) and the domain uses `ParkingSystem::current()`.
This keeps the diagram's signatures unchanged.

---

## 2. Object-oriented principles

| Principle | Where |
|---|---|
| **Encapsulation** | All attributes are private/protected exactly as in the diagram (`-` / `#`); state changes only through operations (e.g. `Fine::markPaid()`, `Permit::revoke()`, `Reservation::expire()`). Persistence restores private state through friendship instead of public setters. |
| **Inheritance** | `User` ← `Student`, `Faculty`, `Staff`, `Administrator`, `SecurityPersonnel`; `Permit` ← `UniversityPermit`, `VisitorPermit` (the generalizations of the class diagram). |
| **Polymorphism** | `User::getCategory()` / `isAuthorizedForZone()` and `Permit::getCredentialType()` / `validateAccess()` are virtual. `Permit::isValid()` is a template method that calls the subclass' `validateAccess(now)`; the gate (`PermitVerifier::checkRestrictions`) treats RFID university permits and QR visitor passes uniformly. |
| **Abstraction** | `User` and `Permit` are abstract (pure virtual functions); `IDataStore` abstracts persistence; `PaymentGateway` and `NavigationService` are adapters for external systems. |

## 3. SOLID in the refined design

| Principle | Application |
|---|---|
| **S**ingle responsibility | Model classes own their rules; `LoginAttemptTracker` only counts failed logins; `PasswordHasher` only hashes; `JsonDataStore` only serialises; each controller handles one use-case area; each view one role. |
| **O**pen/closed | New user categories or permit types are added by subclassing `User`/`Permit` without changing the gate logic; all business values are in `ParkingRules`; another storage (e.g. SQLite) is a new `IDataStore` implementation. |
| **L**iskov substitution | Any `User` subclass can be passed where a `User` is expected (zone checks, notifications); any `Permit` subclass works with `PermitVerifier`, `GateBarrier` and `Permit::isValid()`. |
| **I**nterface segregation | Views depend only on the controller they use (`app.parking()`, `app.enforcement()`, …), not on one large service; `IDataStore` has just `load`, `save`, `dataDirectory`. |
| **D**ependency inversion | Controllers depend on the `IDataStore` abstraction, not on JSON; `Payment` talks to a `PaymentGateway` pointer whose virtual methods can be replaced by a real provider adapter. |

---

## 4. Class-diagram classes (all 28 implemented)

Files are under `src/model/`. Several small classes share one `.cpp` file; each class has its own header.

| Class | Header | Implementation |
|---|---|---|
| `<<abstract>> User` | `User.h` | `User.cpp` |
| `Student`, `Faculty`, `Staff` | `Student.h`, `Faculty.h`, `Staff.h` | `CampusUsers.cpp` |
| `Administrator` | `Administrator.h` | `Administrator.cpp` |
| `SecurityPersonnel` | `SecurityPersonnel.h` | `SecurityPersonnel.cpp` |
| `UniversityManager` | `UniversityManager.h` | `UniversityManager.cpp` |
| `Vehicle` | `Vehicle.h` | `Vehicle.cpp` |
| `VehicleRegistrationRequest` | `VehicleRegistrationRequest.h` | `VehicleRegistrationRequest.cpp` |
| `<<abstract>> Permit`, `UniversityPermit`, `VisitorPermit` | `Permit.h`, `UniversityPermit.h`, `VisitorPermit.h` | `Permits.cpp` |
| `Visitor` | `Visitor.h` | `Visitor.cpp` |
| `ParkingZone`, `ParkingSpace`, `Reservation`, `ParkingSensor`, `<<external>> NavigationService` | own headers | `ParkingInfrastructure.cpp` |
| `PermitVerifier`, `GateBarrier`, `AccessLog`, `SecurityAlert` | own headers | `AccessControl.cpp` |
| `Violation`, `Fine`, `Payment`, `<<external>> PaymentGateway` | own headers | `Enforcement.cpp` |
| `Notification` | `Notification.h` | `Notification.cpp` |
| `Report` | `Report.h` | `Report.cpp` |

Associations are implemented as members: owning `std::shared_ptr` for
composition/aggregation and forward links (e.g. `ParkingZone` → `ParkingSpace`,
`Violation` → `Fine`, `User` → `Vehicle`), `std::weak_ptr` for back-links
(e.g. `Vehicle` → owner, `Reservation` → space). Getters/setters were added where
the views or persistence need to read or set an attribute.

---

## 5. Extra classes (not in the class diagram)

| Extra class | Layer | Why it was needed |
|---|---|---|
| `ParkingSystem` (+ `OutboxEntry` struct) | Model | Aggregate root / repository owning all entities; look-ups (by e-mail, RFID, plate, QR …); time-driven rules (`refresh()`: FR-30 no-show release, overdue fines, permit expiry, suspension/restoration); occupancy bookkeeping for gate entry/exit; notification delivery and the simulated SMS/e-mail outbox. |
| `Clock` | Model support | Single source of "now" with a simulation offset, so grace periods, lock-outs and due dates can be demonstrated and tested. |
| `ParkingRules` (namespace) | Model support | All business values agreed with the owner (fees, limits, fines, durations). |
| `DomainError` | Model support | Exception for business-rule rejections (duplicate plate, zone full, …). |
| `PasswordHasher` | Model support | SHA-256 so `User::passwordHash` never stores plain passwords; also signs QR tokens. |
| `UniversityDirectory` (+ `DirectoryRecord`) | Model support | Simulated external university directory used by FR-02. |
| `LoginAttemptTracker` | Model support | FR-04 failure counter and lock expiry (the `User` class has no attribute for it). |
| `TextUtil` (namespace) | Model support | String helpers (plate normalisation, money format, e-mail check). |
| `IDataStore`, `JsonDataStore` | Persistence | Persistence abstraction and JSON implementation. |
| `SeedData` (+ `SeedAssets`) | Persistence | Creates the demo data on first run through the real domain operations. |
| `ControllerContext` (+ `OpResult`) | Controller | Shared access to the model, saving, change notification, file import. |
| `ApplicationController` | Controller | Front controller: owns model, store and feature controllers; start-up and periodic rules. |
| `AuthController` | Controller | UC-01, FR-01…FR-06, session and role. |
| `VehicleController` | Controller | UC-02/UC-03 (draft request + fee payment), vehicle profile. |
| `ParkingController` | Controller | UC-04, map & navigation, UC-05 reservations. |
| `EnforcementController` | Controller | Permit verification, UC-06 violations, alerts, UC-07 fines. |
| `VisitorController` (+ `VisitorDetails`) | Controller | FR-31…FR-35, UC-08. |
| `AdminController` | Controller | FR-13, FR-45, FR-46 administration, manual gate override. |
| `ReportController` | Controller | FR-46 reports, UR-MG-01/02. |
| `SimulationController` | Controller | Agreed in-app simulation of gates, sensors, clock and outbox. |
| `MainWindow`, `LoginView`, `CampusUserView`, `AdminView`, `SecurityView`, `ManagerView` | View | One screen per role. |
| `SimulatorWindow` | View | Simulated hardware / external systems. |
| `RegisterVehicleDialog`, `PaymentDialog` | View | UC-02 and its `<<include>>` UC-03; fine payment (UC-07). |
| `QrCodeWidget`, `QrPassDialog` | View | Renders real QR codes; display / print / save / share (FR-35). |
| `ParkingMapWidget` | View | Campus map with zone availability and route line (FR-24). |
| `ViewUtils`, `Theme`, `SampleAssets` | View | Conversions/table helpers, style sheet, sample evidence photo + license PDF for the demo data. |
| `ApiRouter` (+ `ApiRequest`, `ApiResponse`) | Controller | Mobile app: turns a phone request into calls on a per-phone set of the controllers above; pairing code, tokens, role checks (Section 1.1). |
| `MobileServer` | Network (PC) | Minimal HTTP/1.1 server (Qt Network) on port 8765 that passes requests to `ApiRouter`; lists the PC's Wi-Fi addresses. |
| `MobileConnectionDialog` | View (PC) | Turns the phone connection on/off, shows the PC address, pairing code, paired phones and recent requests. |
| `ApiClient` | Controller (phone) | Sends the phone's requests to the PC, remembers the PC address and token, reads files picked on the phone for upload. |
| `QrImageProvider` | View (phone) | Draws QR codes (`image://qr/...`) for the permit and visitor passes. |
| QML screens (`src/mobile/qml`) | View (phone) | `Main`, `ConnectPage`, `LoginPage`, `RegisterPage`, `VerifyPage`, `ResetPage`, `CampusHome` (+ `PermitTab`, `ParkingTab`, `ReserveTab`, `FinesTab`, `MoreTab`), `PaymentPage`, `VehiclesPage`, `RegisterVehiclePage`, `NotificationsPage`, `QrPage`, `VisitorPage`, `SecurityHome` (+ `VerifyTab`, `ViolationTab`, `GateVisitorTab`, `AlertsTab`) and small building blocks (`AppPage`, `TabPage`, `Card`, `Banner`, `StatusChip`, `DateTimeField`, `CampusMap`, `VisitorFields`, `KeepFocusVisible`, `SectionTitle`, `Hint`, `Style`). |

Third-party code (not written by the team): **nlohmann/json** (MIT) and the
**Nayuki QR Code generator** (MIT) in `third_party/`; **GoogleTest** for the tests.

---

## 6. Deviations from the Phase 2 diagrams

Rule agreed with the owner: *the class diagram wins over the sequence diagrams;
only parameters a functional requirement strictly needs are added; every deviation is listed here.*

### 6.1 Signatures and attributes

| Class | Diagram | Code | Reason |
|---|---|---|---|
| `User` | `register(universityId, email, password)` | `registerAccount(...)` | `register` is a reserved C++ keyword. |
| `User` | `submitVehicleRegistration(plate, model, color)` | `+ make, licenseDocRef` | FR-07 requires the make and the uploaded license. |
| `User` | `payFine(fineId, method)` | kept + extra `payFines(fineIds, method)` | FR-42 / UC-07: pay one *or more* fines in one transaction. |
| `User` | – | transient `loggedIn_` flag, `getPermit()`, `countActiveVehicles()` | Backs `login()`/`logout()`; helpers for FR-09 and the "one permit per user" rule. |
| All | operations returning an entity | return `std::shared_ptr<T>` | Callers get the stored object itself (entity identity), not a copy. |
| `Administrator`, `SecurityPersonnel` | no overrides shown | `getCategory()` and `isAuthorizedForZone()` overrides | They are abstract in `User`; without overrides the classes could not be instantiated. |
| `Administrator` | `generateTemporaryVisitorPass(visitorId, from, to)` | `+ zoneId` | UC-08 step 3 (admin selects the zone); SD-06 also passes `zoneId`. |
| `SecurityPersonnel` | `recordViolation(plate, type, description)` | `+ location, evidenceRef` | FR-38 (location + photographic evidence); SD-03 passes the evidence. |
| `SecurityPersonnel` | `registerVisitorAtGate(name, plate, from, to)` | `+ visitorId, phone, hostDepartment, purpose` | FR-32 lists ID, phone and host department as mandatory. |
| `VehicleRegistrationRequest` | `submit()`, `markApproved()` | `+ confirmFeePayment(method)`, `+ reject(reason)`, attribute `rejectionReason` | Messages of SD-02 and SD-04; the reason is shown to the owner. |
| `Permit` | `revoke()`, `expire()` | `+ suspend()`, `activate()`, `renew(date)` | Permit suspension by overdue fines and restoration (UC-07, FR-42); reactivate / renew (FR-45); issuing a pending visitor request. |
| `VisitorPermit` | – | associations to its `ParkingZone` and `Visitor` | UC-08 step 3 (permitted zone) and notifications. |
| `Reservation` | `create()`, `cancel()`, `overlapsWith()` | `+ activate()`, `complete()`, `expire()` | Transitions of the "Reserve Parking Space" state diagram (parkingTimeStarts, releaseSpace, gracePeriodExpired). |
| `ParkingSpace` | – | `+ refreshStatus()` | State diagram `entry / releaseSpot()`. |
| `Fine` | `markPaid()`, `isPaid()` | `+ markOverdue()`, `markPaymentPending()`, `markPaymentFailed()`, `retryPayment()`, `isOverdue()` | Transitions of the "Pay Parking Fine" state diagram. |
| `Violation` | – | attribute `plateNumber` | SD-03 constructs the violation with the plate; UC-06 2a logs unregistered vehicles "against the plate number". |
| `Report` | – | attribute `content` | The diagram has no attribute for the generated report body. |
| `AccessLog` | `getEventsByPeriod(start, end)` | `static` | It queries the whole log, so it belongs to the class, not an instance. |
| `GateBarrier` | `scanCredential()` | `+ scanExit()`, attribute `lastMessage` | FR-20 requires exit events; the message explains the gate decision. |
| `PermitVerifier` | – | `+ resetFailedAttempts()`, `reportInvalidPermitUse()`, `getLastDenialReason()` | Consecutive-failure counting and FR-43 alerts for expired/revoked permits. |
| `ParkingSensor` | – | `simulateVehiclePresence()`, `setOnline()` | Agreed in-app simulation of the sensor hardware. |
| `PaymentGateway` | – | `setSimulatedOutcome()`, `chargedCount()` | Agreed simulation of the external gateway (success / decline / timeout paths). |
| `Payment` | – | attribute `attempts`, `receiptText()`, `setGateway()` | SD-02 retry loop; receipts (UC-03 step 6, FR-42). |
| `NavigationService` | – | static `landmarks()` | Starting points for routes and the map. |
| `Visitor` | – | `visitorId` holds the national ID / passport number | FR-32 "identification details" without adding an attribute. |
| `UniversityManager` | no password attribute | credentials kept by `ParkingSystem` | The class is not a `User`; agreed separate management sign-in. |

### 6.2 Behaviour where diagrams disagreed (owner's decisions)

| Topic | Diagrams | Implemented |
|---|---|---|
| Vehicle creation | UC-02 / activity diagram save the vehicle at submission; SD-04 creates it at approval | Created when the paid request is submitted (status *Pending Approval*); `markApproved()` flips it to *Approved* and returns it. An unpaid/abandoned request saves nothing (UC-02 4a). |
| Permit cardinality | Class diagram: one `UniversityPermit` per `Vehicle`; FR-14/17: permit tied to the user's one RFID card | **One permit per user**, created at the first approval and shared by the user's later approved vehicles. |
| SD-04 `Permit(permitId, allowedZones, expiryDate)` | abstract `Permit` with zones | `UniversityPermit(permitId, rfidCardId, expiryDate)`; zones come from the holder's category and the admin's access rules (FR-19). |
| Unpaid vs overdue fines | FR-27/UC-05 text: overdue; UC-05 activity: unpaid | Only **overdue** fines restrict privileges; they suspend the permit and block reservations until paid. |
| Unregistered plate | UC-06 2a logs it; SD-03 / activity diagram raise an alert, no fine | Logged with evidence + alert; no fine. |
| Payment failure | UC-02 4a abort; state diagram PaymentFailed → retryPayment; UC-07 5a / AT-42: a declined fine "remains Unpaid" | Registration: the payment dialog allows retry; cancelling saves nothing. Fines: after a failed attempt the fine goes PaymentFailed → `retryPayment()` → *Unpaid* (or *Overdue* past its due date), so it shows as unpaid and can be paid again; the failed attempt stays recorded as a *Declined* / *Failed* payment. |
| Visitor request at the gate | FR-31 request; `registerVisitorAtGate` returns `VisitorPermit` | Returns a *Pending* `VisitorPermit` (the request); the admin issues it (UC-08). |
| Sequence-diagram names | e.g. `Visitor(visitorId, name, phone, purpose)`, `requestTempPass()`, `zone.reserveSpace()`, `sensor.readOccupancyStatus()` | Class-diagram names used: `Visitor(visitorId, fullName, phone)`, `submitRequest()`, `User::reserveSpace()`, `ParkingSensor::detectStatus()/sendReading()`. |
| Use-case actor "IT System Admin" performs the manual gate override | `Administrator::performManualOverride()` | Done by the Administrator, as in the class diagram. |
| Professors / TAs | FR-01 lists them; class diagram has Student/Faculty/Staff | They register as `Faculty` ("verified teaching staff", FR-25). |

---

## 7. Traceability (requirement → code → automated test)

| FR | Main implementation | Test |
|---|---|---|
| FR-01 | `AuthController::registerAccount`, `User::registerAccount` | `AT01_…` |
| FR-02 | `UniversityDirectory::verify`, `User::verifyIdentity` | `AT02_…` |
| FR-03 | `User::login` | `AT03_…` |
| FR-04 | `LoginAttemptTracker`, `AuthController::login` | `AT04_…` |
| FR-05 | `User::logout`, `AuthController::logout` | `AT05_…` |
| FR-06 | `AuthController::requestPasswordReset/resetPassword`, `User::resetPassword` | `AT06_…` |
| FR-07 | `User::submitVehicleRegistration`, `VehicleController::startRegistration` | `AT07_…`, `UC02_DocumentType…` |
| FR-08 | `ParkingSystem::findVehicleByPlate` check | `AT08_…` |
| FR-09 | `ParkingRules::maxVehicles` check | `AT09_…` |
| FR-10 | `ParkingRules::registrationFee` | `AT10_…` |
| FR-11 | `VehicleRegistrationRequest::confirmFeePayment`, `Payment::process` | `AT11_…` |
| FR-12 | `Payment::process` timeout query, `PaymentGateway::getResponse` | `AT12_…` |
| FR-13 | `Administrator::approve/rejectVehicleRequest` | `AT13_…` |
| FR-14 | `UniversityPermit::linkRFID` | `AT14_…` |
| FR-15 | `Permit::generateQRCode` (signed, unique) | `AT15_…` |
| FR-16 | `PermitVerifier::verifyByRFID/verifyByQR`, `SecurityPersonnel::scanPermit` | `AT16_…` |
| FR-17 | same permit record for both methods | `AT17_…` |
| FR-18 | `PermitVerifier::checkRestrictions`, `Permit::validateAccess` | `AT18_…` |
| FR-19 | `ParkingZone::setAccessRules/isAccessibleBy`, `User::isAuthorizedForZone` | `AT19_…` |
| FR-20 | `GateBarrier::scanCredential/scanExit`, `AccessLog::record` | `AT20_…` |
| FR-21 | `ParkingSensor::sendReading`, `ParkingZone::getAvailableSpaces` | `AT21_…` |
| FR-22 | `ParkingSystem::isZoneFeedDelayed` | `AT22_…` |
| FR-23 | `User::viewZoneAvailability` | `AT23_…` |
| FR-24 | `User::viewParkingMap/requestNavigation`, `NavigationService::getRoute`, `ParkingMapWidget` | `AT24_…` |
| FR-25 | `Faculty::isAuthorizedForZone` + Zone B rules | `AT25_…` |
| FR-26 … FR-29 | `User::reserveSpace`, `ParkingSpace::isAvailable`, `Reservation` | `AT26_…` … `AT29_…`, `UC05_…` |
| FR-30 | `ParkingSystem::refresh`, `Reservation::isNoShow/expire` | `AT30_…` |
| FR-31 | `Visitor::submitRequest`, `SecurityPersonnel::registerVisitorAtGate` | `AT31_…` |
| FR-32 | `VisitorController::registerAndIssue` | `AT32_…` |
| FR-33 | capacity check in `Administrator::generateTemporaryVisitorPass` | `AT33_…` |
| FR-34 | `Permit::generateQRCode` with access period, `VisitorPermit::validateAccess` | `AT34_…` |
| FR-35 | SMS to the visitor, `QrPassDialog`, `VisitorController::lookupPasses` | `AT35_…` |
| FR-36 … FR-40 | `SecurityPersonnel::recordViolation`, `Violation::record/generateFine/notifyOwner` | `AT36_…` … `AT40_…` |
| FR-41, FR-42 | `User::viewFines/payFines`, `ParkingSystem::syncPermitSuspension` | `AT41_…`, `AT42_…` |
| FR-43 | `PermitVerifier::handleFailedAttempt/reportInvalidPermitUse`, `SecurityAlert::raise` | `AT43_…` |
| FR-44 | escalation in `SecurityPersonnel::recordViolation` | `AT44_…` |
| FR-45 | `Administrator::updateUserAuthorization/managePermit`, `AdminController::setVehicleBlacklisted` | `AT45_…` |
| FR-46 | `Administrator::manageZone`, `Report::generate…`, `UniversityManager::viewReports/identifyPeakDemand` | `AT46_…` |

Non-functional requirements in the prototype: passwords are stored as salted
SHA-256 hashes and every protected operation checks the session and role
(NFR-03, NFR-04); QR tokens carry a signature so altered codes are rejected.
NFR-01/02 (response time) are met easily by the in-memory model. NFR-06
(availability), NFR-07 (usability testing), NFR-08 (web browsers) and NFR-09
(daily backups) are covered in Section 8.

**NFR-05 (encrypted transport) is not met by the phone connection.** The phone
app and the PC talk plain HTTP over the local Wi-Fi: only a paired phone (6-digit
code shown on the PC, then a random 128-bit token) is served, but someone on the
same Wi-Fi could read the traffic, including passwords typed on the phone.
A deployed system would serve HTTPS with a certificate; the prototype leaves this
out because the PC has no certificate a phone would trust.

Everything the prototype simplifies or leaves out is listed in Section 8.

---

## 8. Limitations and simplifications of the prototype

Everything the Phase 1/2 documents ask for that this prototype does not do, or
does in a simpler way, in one place. Deviations from the diagrams' signatures are
in Section 6.

### 8.1 Mobile app and network

| Topic | What the documents say | What the prototype does | Why |
|---|---|---|---|
| Where the data lives | A central system that users reach from their phones (Assumptions, Interface constraint) | The **Erkenly desktop app on a PC is the server** and keeps the only copy of the data. Phones work only while that app is open with *Mobile* turned on, and only on the **same Wi-Fi** (Section 1.1). Guest / campus networks that block device-to-device traffic do not work. | Owner's decision ("PC as the Wi-Fi server"); a cloud server was out of scope. |
| Encrypted communication | NFR-05 | **Not met.** Plain HTTP on port 8765. Only paired phones (6-digit code + 128-bit token) are served, but traffic, including passwords typed on a phone, can be read by others on the same Wi-Fi. | HTTPS needs a certificate the phone trusts; the PC has none. Use a trusted Wi-Fi or the phone's hotspot. |
| Connection drops | Environmental constraint 2: stay stable during temporary drops | The phone shows "Cannot reach the PC" and the user tries again; there is no offline mode or queue of pending actions. | Prototype scope. |
| Platforms | NFR-08: two latest versions of common web browsers + responsive mobile interface | **Desktop app (built and tested on Windows and Linux) + Android app.** No web version and no iPhone app. | The brief allows any architecture; Android was the owner's choice for the phone. |
| Android version | – | The APK targets **Android 16 (SDK 36)**. It installs and runs on newer phones too. | Apps targeting Android 17 need an extra "local network" permission to reach the PC; without it pairing times out. |
| App signing | – | The downloadable APK is **debug-signed**, so Android warns about an unknown developer. Not published on Google Play. | Demo build; a release key is not needed for the course. |
| Roles on the phone | – | Campus users, security officers and visitors. **Administrators and university management use the desktop app only.** | Owner's decision. |

### 8.2 External systems and hardware (all simulated, Phase 1 out-of-scope list)

| External system | Prototype |
|---|---|
| RFID readers, QR scanners, gate barriers | Desktop **Simulator › Gate scanner**: the credential is typed or picked. The security officer's handheld verifier (desktop and phone) also takes typed RFID numbers / QR text. **No camera scanning** of QR codes or licence plates (FR-16, FR-36 "scan"); plates are typed. |
| Parking sensors | **Simulator › Parking sensors**: car arrives / leaves, sensor offline / online. |
| Payment gateway (cards, Fawry, mobile wallet) | Simulated gateway; the tester chooses its response (approve, decline, timeout, unavailable). **No money moves.** |
| SMS and e-mail | Messages go to **Simulator › SMS / e-mail outbox** (including verification and reset codes); nothing is really sent. |
| University directory | A built-in list of demo students and staff (`UniversityDirectory`). |
| Navigation service | Built-in text directions between campus landmarks and zones; no real map service or GPS. |
| Time | **Simulator › Clock** moves the time forward to demonstrate grace periods, overdue fines and lock-outs. |

### 8.3 Smaller differences from the use cases and acceptance tests

| Topic | Documents | Prototype |
|---|---|---|
| Full name at registration | UC-01 step 2 and AT-01 list the full name as an input | The name is **taken from the university directory** record that matches the ID and e-mail, so it cannot be mistyped. |
| Visitor QR code | UC-08 step 4: "unique **encrypted** QR code" | The QR code is **signed** (tamper-proof: an altered code is rejected) but its content (pass ID, validity period) is readable, not encrypted. |
| Data storage | Security / regulatory constraints: personal data securely stored | JSON files in the `data` folder on the PC. **Passwords are stored only as SHA-256 hashes salted with the user ID** (never in plain text); the other files are readable by anyone with access to that PC. |

### 8.4 Non-functional requirements that are not demonstrated

| NFR | Status |
|---|---|
| NFR-01, NFR-02 (response times) | Responses are effectively instant with the demo data, but **no load test** was run. |
| NFR-06 (99.5 % availability) | Not applicable to a single-PC prototype. |
| NFR-07 (90 % of first-time students register within 5 minutes) | **No usability test** with students was carried out. |
| NFR-09 (daily backup and restore) | **No automatic backup.** Copy the `data` folder to back up; *File › Reset demo data* restores the demo data. |

