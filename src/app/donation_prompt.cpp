#include "app/donation_prompt.h"

namespace app {

namespace {

constexpr qint64 kDayMs = 24LL * 60 * 60 * 1000;
constexpr qint64 kGraceMs = 7 * kDayMs;
constexpr qint64 kRepeatMs = 30 * kDayMs;
constexpr int kMinLaunches = 3;

}  // namespace

QString donationUrl()
{
    // Matches .github/FUNDING.yml (ko_fi: realdialga).
    return QStringLiteral("https://ko-fi.com/realdialga");
}

DonationState loadDonationState(const QSettings& settings)
{
    DonationState state;
    state.firstSeenMs = settings.value(QStringLiteral("donation/firstSeenMs"), 0)
                            .toLongLong();
    state.lastNagMs = settings.value(QStringLiteral("donation/lastNagMs"), 0)
                          .toLongLong();
    state.launches = settings.value(QStringLiteral("donation/launches"), 0).toInt();
    state.optedOut =
        settings.value(QStringLiteral("donation/optedOut"), false).toBool();
    return state;
}

void saveDonationState(QSettings& settings, const DonationState& state)
{
    settings.setValue(QStringLiteral("donation/firstSeenMs"), state.firstSeenMs);
    settings.setValue(QStringLiteral("donation/lastNagMs"), state.lastNagMs);
    settings.setValue(QStringLiteral("donation/launches"), state.launches);
    settings.setValue(QStringLiteral("donation/optedOut"), state.optedOut);
    settings.sync();
}

DonationState recordLaunch(QSettings& settings, qint64 nowMs)
{
    DonationState state = loadDonationState(settings);
    if (state.firstSeenMs <= 0 || state.firstSeenMs > nowMs)
        state.firstSeenMs = nowMs;
    if (state.lastNagMs > nowMs)
        state.lastNagMs = 0;
    ++state.launches;
    saveDonationState(settings, state);
    return state;
}

bool shouldShowDonationNag(const DonationState& state, qint64 nowMs)
{
    if (state.optedOut)
        return false;
    if (state.firstSeenMs <= 0 || state.firstSeenMs > nowMs)
        return false;
    if (state.launches < kMinLaunches)
        return false;
    if (nowMs - state.firstSeenMs < kGraceMs)
        return false;
    // After a clock rollback, wait until the clock catches up to the last nag.
    if (state.lastNagMs > nowMs)
        return false;
    if (state.lastNagMs > 0 && nowMs - state.lastNagMs < kRepeatMs)
        return false;
    return true;
}

void recordNagShown(QSettings& settings, qint64 nowMs)
{
    DonationState state = loadDonationState(settings);
    state.lastNagMs = nowMs;
    saveDonationState(settings, state);
}

void setDonationOptedOut(QSettings& settings, bool optedOut)
{
    DonationState state = loadDonationState(settings);
    state.optedOut = optedOut;
    saveDonationState(settings, state);
}

void resetDonationPrompt(QSettings& settings)
{
    settings.remove(QStringLiteral("donation"));
    settings.sync();
}

}  // namespace app
