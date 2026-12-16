#include "SeedData.h"

#include "Administrator.h"
#include "Faculty.h"
#include "GateBarrier.h"
#include "ParkingSensor.h"
#include "ParkingSpace.h"
#include "ParkingSystem.h"
#include "ParkingZone.h"
#include "SecurityPersonnel.h"
#include "Staff.h"
#include "Student.h"
#include "UniversityManager.h"
#include "UniversityPermit.h"
#include "VehicleRegistrationRequest.h"
#include "Visitor.h"
#include "support/ParkingRules.h"
#include "support/PasswordHasher.h"

#include <ctime>
#include <stdexcept>

namespace {
using namespace std::chrono;

// Local midnight of the real current day.
Clock::TimePoint localMidnightToday() {
    std::time_t now = system_clock::to_time_t(system_clock::now());
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    local.tm_hour = 0;
    local.tm_min = 0;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    return system_clock::from_time_t(std::mktime(&local));
}

void setSimulatedTime(Clock::TimePoint target) {
    Clock::setOffset(duration_cast<seconds>(target - system_clock::now()));
}

Clock::TimePoint at(Clock::TimePoint midnight, int daysAgo, int hour, int minute) {
    return midnight - hours(24 * daysAgo) + hours(hour) + minutes(minute);
}

std::shared_ptr<User> makeCampusUser(ParkingSystem& system, const DirectoryRecord& record,
                                     const std::string& password) {
    const std::string id = system.nextId("USR");
    std::shared_ptr<User> user;
    if (record.category == ParkingRules::kStudent)
        user = std::make_shared<Student>(id, record.program, record.academicYear);
    else if (record.category == ParkingRules::kFaculty)
        user = std::make_shared<Faculty>(id, record.department, record.rank);
    else
        user = std::make_shared<Staff>(id, record.staffId, record.unit);
    if (!user->registerAccount(record.universityId, record.email, password))
        throw std::logic_error("Seed account rejected: " + record.email);
    user->setFullName(record.fullName);
    user->setPhone(record.phone);
    user->setRfidCardId(record.rfidCardId);
    user->verifyIdentity();
    system.addUser(user);
    return user;
}

std::shared_ptr<VehicleRegistrationRequest> registerVehicle(ParkingSystem& system, const std::shared_ptr<User>& user,
                                                            const std::string& plate, const std::string& make,
                                                            const std::string& model, const std::string& color,
                                                            const std::string& documentRef) {
    system.paymentGateway().setSimulatedOutcome(PaymentGateway::SimulatedOutcome::Approve);
    auto request = user->submitVehicleRegistration(plate, make, model, color, documentRef);
    if (!request->confirmFeePayment("Credit Card")) throw std::logic_error("Seed fee payment failed");
    return request;
}

std::shared_ptr<ParkingZone> makeZone(ParkingSystem& system, const std::string& id, const std::string& name,
                                      int capacity, const std::vector<std::string>& categories, bool reservations,
                                      double latitude, double longitude, const std::string& gateId) {
    auto zone = std::make_shared<ParkingZone>(id, name, capacity);
    zone->setAccessRules(categories);
    zone->setReservationEnabled(reservations);
    zone->setLocation(latitude, longitude);
    zone->addGate(std::make_shared<GateBarrier>(gateId, name + " entrance"));
    system.addZone(zone);
    return zone;
}

void parkBackgroundCars(ParkingSystem& system, const ParkingZone& zone, int firstSpace, int lastSpace) {
    for (int number = firstSpace; number <= lastSpace; ++number) {
        const auto& space = zone.getSpaces().at(static_cast<std::size_t>(number - 1));
        if (auto sensor = system.sensorForSpace(space->getSpaceId())) {
            sensor->simulateVehiclePresence(true);
            sensor->sendReading();
        }
    }
}
} // namespace

void SeedData::populate(ParkingSystem& system, const SeedAssets& assets) {
    ParkingSystem::bind(&system);
    system.clear();
    const auto midnight = localMidnightToday();
    setSimulatedTime(at(midnight, 4, 9, 0));   // accounts were created four days ago

    // --- simulated university directory (FR-02) ---------------------------------
    std::vector<DirectoryRecord> records{
        {"20230001", "ahmed.hassan@cu.edu.eg", "Ahmed Hassan", ParkingRules::kStudent, "01001234567", "RFID-1001",
         "Computer Science", 3, "", "", "", ""},
        {"20230002", "mariam.adel@cu.edu.eg", "Mariam Adel", ParkingRules::kStudent, "01007654321", "RFID-1002",
         "Information Systems", 2, "", "", "", ""},
        {"20230003", "omar.khaled@cu.edu.eg", "Omar Khaled", ParkingRules::kStudent, "01005551234", "RFID-1003",
         "Artificial Intelligence", 1, "", "", "", ""},
        {"F1001", "sara.nabil@cu.edu.eg", "Dr. Sara Nabil", ParkingRules::kFaculty, "01223334445", "RFID-2001", "", 0,
         "Computer Science", "Professor", "", ""},
        {"F1002", "youssef.ali@cu.edu.eg", "Eng. Youssef Ali", ParkingRules::kFaculty, "01224445556", "RFID-2002", "",
         0, "Information Technology", "Teaching Assistant", "", ""},
        {"S5001", "hany.mostafa@cu.edu.eg", "Hany Mostafa", ParkingRules::kStaff, "01115556667", "RFID-3001", "", 0, "",
         "", "STF-5001", "Student Affairs"},
        {"S5002", "nour.samir@cu.edu.eg", "Nour Samir", ParkingRules::kStaff, "01116667778", "RFID-3002", "", 0, "", "",
         "STF-5002", "Finance"},
    };
    for (const auto& record : records) system.directory().addRecord(record);

    // --- zones, gates and sensors --------------------------------------------------
    using R = std::vector<std::string>;
    const auto zoneA = makeZone(system, "Z-A", "Zone A - Student Main Lot", 12, R{ParkingRules::kStudent}, true,
                                30.02610, 31.20820, "G-A1");
    const auto zoneB = makeZone(system, "Z-B", "Zone B - Teaching Staff", 8, R{ParkingRules::kFaculty}, true,
                                30.02745, 31.20700, "G-B1");
    const auto zoneC = makeZone(system, "Z-C", "Zone C - Staff Lot", 8,
                                R{ParkingRules::kStaff, ParkingRules::kAdministrator, ParkingRules::kSecurity}, false,
                                30.02800, 31.20980, "G-C1");
    const auto zoneD = makeZone(system, "Z-D", "Zone D - Overflow Lot", 10,
                                R{ParkingRules::kStudent, ParkingRules::kStaff, ParkingRules::kFaculty}, false,
                                30.02520, 31.20990, "G-D1");
    const auto zoneV = makeZone(system, "Z-V", "Zone V - Visitors", 6, R{ParkingRules::kVisitor}, false, 30.02690,
                                31.21080, "G-V1");
    system.syncSensors();

    // --- university management (separate sign-in) ------------------------------------
    system.addManager(std::make_shared<UniversityManager>("MGR-001", "Campus Operations"),
                      PasswordHasher::hashPassword("MGR-001", "Manager@123"));

    // --- administrator and security officer --------------------------------------------
    auto admin = std::make_shared<Administrator>(system.nextId("USR"), "EMP-001", "Parking Administrator");
    admin->registerAccount("A9001", "admin@cu.edu.eg", "Admin@123");
    admin->setFullName("Parking Admin Office");
    admin->setPhone("0235670001");
    admin->verifyIdentity();
    system.addUser(admin);

    auto officer = std::make_shared<SecurityPersonnel>(system.nextId("USR"), "SEC-17", "Morning");
    officer->registerAccount("SEC9017", "security@cu.edu.eg", "Security@123");
    officer->setFullName("Officer Tarek Fathy");
    officer->setPhone("0235670017");
    officer->verifyIdentity();
    system.addUser(officer);

    // --- campus users (Omar, Eng. Youssef and Nour are left for the registration demo) --
    const auto ahmed = makeCampusUser(system, records[0], "Student@123");
    makeCampusUser(system, records[1], "Student@123");
    const auto sara = makeCampusUser(system, records[3], "Faculty@123");
    const auto hany = makeCampusUser(system, records[5], "Staff@123");

    // --- vehicles: two approved (permits issued), one waiting for review ----------------
    const auto ahmedRequest = registerVehicle(system, ahmed, "ABC 123", "Toyota", "Corolla", "White", assets.licenseDocRef);
    admin->approveVehicleRequest(ahmedRequest->getRequestId());
    const auto saraRequest = registerVehicle(system, sara, "XYZ 789", "BMW", "320i", "Black", assets.licenseDocRef);
    admin->approveVehicleRequest(saraRequest->getRequestId());
    registerVehicle(system, hany, "STF 555", "Hyundai", "Elantra", "Silver", assets.licenseDocRef);

    // --- three days of gate history (for the usage and peak-demand reports) -------------
    const auto gateA = zoneA->getGates().front();
    const auto gateB = zoneB->getGates().front();
    const std::string saraQr = sara->getPermit()->getQrCode();
    for (int daysAgo = 3; daysAgo >= 1; --daysAgo) {
        setSimulatedTime(at(midnight, daysAgo, 7, 50));
        gateA->scanCredential("RFID-1001", "RFID");
        setSimulatedTime(at(midnight, daysAgo, 8, 10));
        gateB->scanCredential(saraQr, "QR");
        setSimulatedTime(at(midnight, daysAgo, 8, 35));
        gateA->scanCredential("RFID-0000", "RFID");   // unknown card -> denied
        setSimulatedTime(at(midnight, daysAgo, 12, 30));
        gateA->scanExit("RFID-1001", "RFID");
        setSimulatedTime(at(midnight, daysAgo, 16, 5));
        gateB->scanExit(saraQr, "QR");
    }

    // --- yesterday's violations: one fined, one unregistered vehicle (alert) ------------
    setSimulatedTime(at(midnight, 1, 10, 15));
    officer->recordViolation("ABC 123", ParkingRules::kUnauthorizedZone,
                             "Student vehicle parked in the teaching-staff zone without authorization.",
                             zoneB->getName(), assets.evidenceRef);
    setSimulatedTime(at(midnight, 1, 14, 0));
    officer->recordViolation("UNK 404", ParkingRules::kBlockingLane, "Unregistered car blocking the fire lane.",
                             "Main ring road near Zone D", assets.evidenceRef);

    // --- back to real time --------------------------------------------------------------
    Clock::reset();

    // An online visitor request waiting for the administrator (FR-31).
    auto visitor = std::make_shared<Visitor>("29801011234567", "Khaled Ibrahim", "01112223334");
    visitor->setPlateNumber("VIS 4321");
    visitor->setHostDepartment("Faculty of Computers & AI");
    visitor->setPurpose("Guest lecture");
    const auto now = Clock::now();
    visitor->submitRequest(now + minutes(30), now + hours(5));

    // Cars currently parked (detected by sensors).
    parkBackgroundCars(system, *zoneA, 6, 9);
    parkBackgroundCars(system, *zoneC, 1, 2);
    parkBackgroundCars(system, *zoneD, 1, 8);
    parkBackgroundCars(system, *zoneV, 1, 1);

    system.paymentGateway().setSimulatedOutcome(PaymentGateway::SimulatedOutcome::Approve);
    system.refresh();
}
