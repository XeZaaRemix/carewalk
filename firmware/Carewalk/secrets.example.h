// Copy this file to secrets.h (same folder) and change the password.
// secrets.h is listed in .gitignore and must never be committed.
#pragma once

constexpr char wifiName[] = "Carewalk";
// 8 to 63 characters. Use a long password: anyone who joins this Wi-Fi
// can download every participant CSV from the device.
constexpr char wifiPassword[] = "change-this-password";
