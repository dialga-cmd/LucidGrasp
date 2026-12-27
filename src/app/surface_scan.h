#pragma once

#include <QByteArray>
#include <QString>
#include <functional>
#include <vector>

namespace app {

class SecretStore;

// One web hit returned by a provider.
struct SurfaceResult {
    QString provider;   // the provider id, e.g. "saucenao"
    QString providerName;  // display name
    QString title;
    QString url;
    QString thumbnail;      // image URL reported by the provider, may be empty
    QByteArray thumbnailData;  // small PNG fetched by the worker; decoded on the GUI thread
    QByteArray fullImage;   // original-size image bytes fetched by the worker, used for fullscreen
    double similarity = 0.0;  // 0-1 where the provider gives a score; -1 when unknown
    QString extra;         // provider-specific note (e.g. trace.moe episode/timestamps)
    QString error;        // non-empty when this provider returned no usable result
    bool exact = false;   // downloaded bytes match the query file byte-for-byte
};

// Progress callback: (done, total, currentProvider).
using SurfaceProgress = std::function<void(int done, int total, const QString& current)>;

// Fired on the calling thread after each provider's results are ready.
// Callers should marshal it to the GUI thread. The batch is the slice of
// results produced by this provider only, in the order it was received.
using SurfaceBatch = std::function<void(const std::vector<SurfaceResult>& batch)>;

// Runs the reverse-image search across every enabled provider for an image
// file on disk. Calls the progress callback on each provider start/finish.
//
// Network work (provider requests and thumbnail downloads) all happens on the
// calling thread, so callers should run this off the GUI thread.
//
// The returned list is stably partitioned: byte-identical exact matches first,
// everything else in the order it was received (by provider in registry order,
// then by each provider's own ranking).
class SurfaceScan {
public:
    explicit SurfaceScan(SecretStore* store);

    // Safe filename for a quoted multipart Content-Disposition header.
    static QString sanitizeMultipartFilename(const QString& path);

    // Same byte-for-byte identity test local indexing uses for EXACT, applied
    // to image bytes downloaded from a web result.
    static bool verifyExact(uint64_t queryHash, const QByteArray& candidateBytes);

    // Stable partition: exact matches first, all other rows (including errors)
    // in the order they were received.
    static void orderResults(std::vector<SurfaceResult>& results);

    // `imagePath` must be a local file path.
    // `cancel` is polled before each provider and while thumbnails download;
    // when it returns true the scan stops early and the results collected so
    // far are still returned.
    // `onBatch` (optional) is called on this thread after each provider's
    // results are parsed and their thumbnails fetched, so a caller can render
    // them one provider at a time without waiting for the whole scan to
    // finish. The returned vector is the full accumulated list.
    std::vector<SurfaceResult>
    search(const QString& imagePath,
           const SurfaceProgress& onProgress = nullptr,
           const SurfaceBatch& onBatch = nullptr,
           const std::function<bool()>& cancel = nullptr);

private:
    SecretStore* store_;
};

}  // namespace app
