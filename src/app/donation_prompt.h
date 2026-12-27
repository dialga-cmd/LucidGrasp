#pragma once

#include <QSettings>
#include <QString>

#include <cstdint>

namespace app {

// LucidGrasp is free software with no license key, no expiry and no locked
// features. This module only schedules a polite, dismissible donation reminder
// (WinRAR-style nag, without a trial or any enforcement).
//
// State lives in QSettings so it follows the user across restarts without any
// network calls or identifiers. All timestamps are Unix milliseconds.

struct DonationState {
    qint64 firstSeenMs = 0;
    qint64 lastNagMs = 0;
    int launches = 0;
    bool optedOut = false;
};

QString donationUrl();

DonationState loadDonationState(const QSettings& settings);
void saveDonationState(QSettings& settings, const DonationState& state);

// Call once on GUI startup. Bumps the launch count and heals a first-seen or
// last-nag timestamp that is in the future (clock rolled back).
DonationState recordLaunch(QSettings& settings, qint64 nowMs);

// True only after the grace period and minimum launches, and no more than once
// per repeat interval. Opting out (or donating) disables it permanently until
// --reset-donation-nag is used.
bool shouldShowDonationNag(const DonationState& state, qint64 nowMs);

void recordNagShown(QSettings& settings, qint64 nowMs);
void setDonationOptedOut(QSettings& settings, bool optedOut);
void resetDonationPrompt(QSettings& settings);

}  // namespace app
