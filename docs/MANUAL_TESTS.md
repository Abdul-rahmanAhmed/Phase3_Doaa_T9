# Manual test script (Phase 3 – manual testing)

Every acceptance test of Phase 2 Section 10 can be executed by hand in the GUI
with the demo data. Start from fresh data (**File › Reset demo data**). The
**Simulator** button (header) opens the gate scanner, sensors, clock and the
SMS/e-mail outbox. The same tests also run automatically (58 GoogleTest tests): `ctest --test-dir build`.

| Test | Steps in the application | Expected result |
|---|---|---|
| AT-01 | Create account tab → role *Student*, ID `20230003`, e-mail `omar.khaled@cu.edu.eg`, password `Omar@2024` twice → *Create account* | "Account created for Omar Khaled", verification dialog opens |
| AT-02 | Try ID `99999999` → rejected. Register Omar as above; open *Simulator › outbox*, copy the 6-digit code; enter a wrong code, then the right one | Unknown/mismatched details rejected; wrong code refused; correct code activates the account |
| AT-03 | Log in `ahmed.hassan@cu.edu.eg` / `Student@123` | Student portal opens with Ahmed's name in the header |
| AT-04 | Log in Mariam with a wrong password 5 times, then the right one. *Simulator › Clock* +15 minutes, log in again | 5th failure: "locked for 15 minutes", e-mail in outbox; correct password refused while locked; accepted after 15 min |
| AT-05 | Log in, press *Log out* | Back on the login page; portal not reachable |
| AT-06 | *Forgot password?* → Mariam's e-mail → *Send reset code* → code from outbox, new password `NewPass2025` | Password changed; old password fails, new one works |
| AT-07 | Mariam → *My Vehicles › Register new vehicle* → plate `MRM 100`, make/model/colour, attach any PDF → *Continue to payment* → *Pay now* | Request shown as *PendingReview*, receipt displayed |
| AT-08 | Mariam registers plate `ABC 123` | "The license plate ABC 123 is already registered." |
| AT-09 | Ahmed tries to register a second vehicle | "maximum of 1 registered vehicle(s) for the Student category" |
| AT-10 | Start a registration as Mariam, Sara and Hany | Payment dialog shows 300 / 200 / 250 EGP |
| AT-11 | Pay with gateway response *Approve the charge* | Payment approved, receipt with transaction number |
| AT-12 | Pay with *Timeout – but the charge went through* | Paid after 1 attempt (receipt "Gateway tries: 1"), no second charge; *Gateway unavailable* → failed after 3 attempts, retry offered |
| AT-13 | Admin → *Vehicle Requests* → select `REQ-0003` → *Approve*; reject another request with a reason | Status *Approved* / *Rejected*; owner notified |
| AT-14 | After approving `REQ-0003`, log in as Hany → *My Permit* | Permit linked to RFID card `RFID-3001` |
| AT-15 | Admin → *Vehicles & Permits* → *Show QR* for UP-0001 and UP-0002 | Different QR codes, each identifies its own permit |
| AT-16 | Security → *Verify Permit* → RFID `RFID-1001` → *Scan / verify*; then QR code of UP-0001 | Both show "Permit UP-0001 is VALID" with holder and vehicle |
| AT-17 | Same as AT-16 | Both methods show the same permit ID and details |
| AT-18 | Simulator gate `G-A1`, RFID `RFID-1001` → *Scan at ENTRY* (granted). Admin revokes UP-0002, scan `RFID-2001` at `G-B1` | Valid → granted; revoked → "ACCESS DENIED … revoked", barrier stays closed (expired: Clock +366 days) |
| AT-19 | Scan `RFID-1001` at `G-B1` (teaching staff) and at `G-A1` | Denied in Zone B, granted in Zone A |
| AT-20 | Note Zone A occupied count; scan Ahmed in and out at `G-A1` | Occupied +1 / available −1 after entry, back after exit; ENTRY and EXIT in the access log |
| AT-21 | Simulator › *Parking sensors* → Zone A → select a free space → *Car arrives* | Zone A occupied count +1 in *Parking Availability* |
| AT-22 | Select a sensor → *Sensor offline* | Availability shows "Status delayed (last known)" and a warning banner |
| AT-23 | Compare *Parking Availability* for Ahmed, Sara, Hany | Only zones of the user's category are listed |
| AT-24 | Ahmed → *Map & Navigation* → click Zone A → *Get directions*; click Zone B | Route shown for Zone A; Zone B: "not authorized … no route" |
| AT-25 | Scan `RFID-2001` (Sara) and `RFID-1001` (Ahmed) at `G-B1` | Faculty granted, student denied |
| AT-26 | Ahmed → *Reservations*: Zone D is not offered. Admin enables reservations for Zone D (*Zones & Rules*) | Zone D appears and can be reserved |
| AT-27 | Mariam (no permit) tries to reserve → rejected. Clock +15 days → Ahmed tries | Rejected without permit; rejected with an overdue fine (permit suspended) |
| AT-28 | Give Mariam a permit (AT-07 + admin approval). Ahmed reserves Space 01 10:00–11:00; Mariam asks for Space 01 10:30–11:30, then 11:00–12:00 | Overlap rejected; adjacent period accepted |
| AT-29 | Reserve a space | Confirmation code `RSV-…`, space *Reserved*, available count −1 |
| AT-30 | Reserve starting in 30 min; Clock +15 min three times + 15 min (past start + 20 min) | Reservation *Expired*, space free again, user notified |
| AT-31 | Login page *Visitors* tab → submit a request; Security → *Visitor at Gate* → submit another | Both appear in Admin → *Visitors › Pending requests* |
| AT-32 | Admin → *Visitors* → fill *Register visitor details and issue* | Visitor saved; leaving the host department empty is refused |
| AT-33 | Issue a visitor pass for a non-visitor zone (only Zone V is offered); issue 7 overlapping passes in Zone V | 7th refused: "at maximum visitor capacity" |
| AT-34 | Issue the pending request `VP-0001` → *Show QR*; scan it at `G-V1` before / during / after its period and at `G-A1` | Granted only inside its validity period and only at the visitor zone |
| AT-35 | After issuing, open Simulator outbox; login page → *Show my pass* with the visitor's ID and phone | SMS with the pass; QR pass displayed, printable, savable, copyable |
| AT-36 | Security → *Log Violation* → plate `xyz 789`, category, location, attach a photo → *Submit* | Violation recorded for `XYZ 789` |
| AT-37 | Enter `ABC 123` → *Look up*; then `ZZZ 999` | Vehicle and owner shown; "Not registered on campus" |
| AT-38 | Submit without a photo, then with all fields | Refused without evidence; saved with category, location, evidence |
| AT-39 | After AT-38 | Fine created with the category amount, status *Unpaid* |
| AT-40 | Log in as the owner → *Notifications*; Simulator outbox | Portal notification + SMS about the violation |
| AT-41 | Ahmed → *Fines & Violations* → select the fine | His fine with evidence photo; Sara sees no fines |
| AT-42 | Clock +15 days (permit suspended) → Ahmed pays with *Decline*, then *Approve* | Declined: still unpaid; approved: *Paid*, receipt, permit *Active* again |
| AT-43 | Scan an unknown card `RFID-9999` three times at `G-C1`; scan a revoked permit | *UNAUTHORIZED_ACCESS* and *EXPIRED_OR_REVOKED_PERMIT* alerts in Security › *Security Alerts* |
| AT-44 | Record *Blocking Lane*; blacklist a vehicle and record a violation; record a 3rd violation for `ABC 123`; record plate `NEW 404` | Escalation / unregistered-plate alerts; a normal first violation raises none |
| AT-45 | Admin → *Users* → suspend Mariam (login refused) → reactivate; *Vehicles & Permits* → revoke / reactivate / renew; blacklist | Changes saved and applied immediately |
| AT-46 | Admin → *Zones & Rules* → change capacity / categories, *Create zone*; *Reports* → generate the three reports; management login → *View reports* | Zone updated (new spaces & gate); reports with entries, violations and peak hour |

## Mobile app (Android)

Preparation: on the PC press **Mobile › Turn on**; on the phone (same Wi-Fi) enter the
PC address and the pairing code. Start from fresh demo data.

| Test | Steps | Expected result |
|---|---|---|
| MT-01 | Phone: enter a wrong pairing code, then the right one | Wrong code refused; right code opens the log-in screen; PC window shows *Paired phones: 1* |
| MT-02 | Phone: log in as `admin@cu.edu.eg` | Refused: "Administrators use the Erkenly desktop app on the PC." |
| MT-03 | Phone: log in as Ahmed (`Student@123`) while the PC is logged in as the administrator | Both stay logged in; phone shows permit UP-0001 with its QR code |
| MT-04 | Phone (Ahmed): *Fines* → *Show evidence photo* → tick the fine → pay with *Decline*, then *Retry* with *Approve* | Photo shown; decline keeps the fine unpaid; approve shows the receipt; PC *Fines & Violations* shows *Paid* |
| MT-05 | Phone (Mariam): *More › Register a new vehicle* → plate `MRM 100`, attach a PDF or photo from the phone → pay | PC administrator sees `MRM 100` in *Vehicle Requests* (PendingReview) straight away; after approval the phone shows the new permit |
| MT-06 | Phone (Ahmed): *Reserve* → zone A, tomorrow, 2 h → *Reserve*; then cancel it | Confirmation code shown; the reservation is listed on the phone and in the PC data; after cancelling it shows *Cancelled* |
| MT-07 | Phone (security): *Verify* `RFID-1001`; *Violation* → plate `ABC 123`, photo from the phone → *Submit* | "Permit UP-0001 is VALID"; violation and fine appear on the PC and in Ahmed's phone *Fines* tab |
| MT-08 | Phone (log-in screen): *I'm a visitor* → request a pass; PC administrator issues it; phone → *Show my pass* | Request appears in the PC *Visitors* tab; after issuing, the phone shows the QR pass |
| MT-09 | PC: *New pairing code*, then use the phone | At its next action the phone returns to the connect screen and asks to pair again |
| MT-10 | PC: *Turn off* (or close the desktop app), then use the phone | Phone shows "Cannot reach the PC ..." |
