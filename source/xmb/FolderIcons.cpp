// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/FolderIcons.h"

#include "log/DebugLog.h"

extern "C"
{
#include "rco_image.h"
}

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace
{
// Samples a pixel is drawn from, along each side.
const int kSamples = 4;

// The app's cloud, measured on the package's own cloud picture (ICON0.PNG, 320 x 176): three
// circles, the flat bottom, and the speech-bubble tail, whose slanted upper edge
// y = slope * x + offset meets the bottom in a point.
struct Circle
{
    double x;
    double y;
    double radius;
};
const Circle kTop = {164.41, 83.08, 55.08};
const Circle kLeft = {119.31, 113.06, 38.80};
const Circle kRight = {219.92, 106.37, 41.38};
const double kBottom = 148.0;
const double kTailSlope = -0.86904;
const double kTailOffset = 193.1689;
// Where the tail's edge meets the bottom: the cloud's leftmost point.
const double kTip = (kBottom - kTailOffset) / kTailSlope;
// Its body's extent: from the tail's root to the right circle's edge, down from its top.
const double kCloudLeft = 58.77;
const double kCloudRight = 261.30;
const double kCloudTop = 28.0;

// The cloud's width of the folder's, and how far below the middle of the folder's body it sits;
// in the system folder's pixels, as are the tab's height and the width of the cloud's rims.
const double kCloudShare = 0.56;
const double kCloudDrop = 2.0;
const double kTabHeight = 13.5;
const double kRim = 1.6;

// The rims' and the pressed cloud's grey and alpha.
const unsigned char kRimGrey = 245;
const unsigned char kRimAlpha = 214;
const unsigned char kPressedGrey = 230;
const unsigned char kPressedAlpha = 150;
const unsigned char kLipGrey = 214;

// A squared distance farther than any on a canvas, yet small enough to add a canvas's to.
const double kFar = 1e12;

/** A byte's value, rounded, of a value from 0 to 255 (the console's library has no lround). */
unsigned char RoundedByte(double value)
{
    return static_cast<unsigned char>(value + 0.5);
}

bool InCircle(const Circle &circle, double x, double y)
{
    const double dx = x - circle.x;
    const double dy = y - circle.y;
    return dx * dx + dy * dy <= circle.radius * circle.radius;
}

/** Whether a point of the cloud's measured picture is in the cloud. */
bool InCloud(double x, double y)
{
    if (y > kBottom)
    {
        return false;
    }
    return InCircle(kTop, x, y) || InCircle(kLeft, x, y) || InCircle(kRight, x, y) ||
           (x >= kLeft.x && x <= kRight.x && y >= kTop.y) ||
           (x >= kTip && x <= kLeft.x && y >= kTailSlope * x + kTailOffset);
}

/**
 * Turns a line of squared distances into the squared distances to their nearest zero, along the
 * line: the lower envelope of parabolas of Felzenszwalb and Huttenlocher, "Distance Transforms of
 * Sampled Functions", https://theoryofcomputing.org/articles/v008a019/.
 */
void LineDistances(std::vector<double> &line)
{
    const std::size_t n = line.size();
    const std::vector<double> given = line;
    std::vector<std::size_t> parabolas(n);
    std::vector<double> bounds(n + 1);
    const auto meet = [&given](std::size_t q, std::size_t p)
    {
        return ((given[q] + double(q) * double(q)) - (given[p] + double(p) * double(p))) /
               (2.0 * double(q) - 2.0 * double(p));
    };
    std::size_t k = 0;
    bounds[0] = -std::numeric_limits<double>::infinity();
    bounds[1] = std::numeric_limits<double>::infinity();
    for (std::size_t q = 1; q < n; ++q)
    {
        double s = meet(q, parabolas[k]);
        while (s <= bounds[k])
        {
            --k;
            s = meet(q, parabolas[k]);
        }
        ++k;
        parabolas[k] = q;
        bounds[k] = s;
        bounds[k + 1] = std::numeric_limits<double>::infinity();
    }
    k = 0;
    for (std::size_t q = 0; q < n; ++q)
    {
        while (bounds[k + 1] < double(q))
        {
            ++k;
        }
        const double d = double(q) - double(parabolas[k]);
        line[q] = d * d + given[parabolas[k]];
    }
}

/**
 * Each cell's distance to the nearest cell that is the given way, in cells.
 * @param cells width * height of them, row after row
 */
std::vector<double> DistancesTo(const std::vector<bool> &cells, std::size_t width,
                                std::size_t height, bool way)
{
    std::vector<double> distances(cells.size());
    for (std::size_t i = 0; i < cells.size(); ++i)
    {
        distances[i] = cells[i] == way ? 0.0 : kFar;
    }
    std::vector<double> line(height);
    for (std::size_t x = 0; x < width; ++x)
    {
        for (std::size_t y = 0; y < height; ++y)
        {
            line[y] = distances[y * width + x];
        }
        LineDistances(line);
        for (std::size_t y = 0; y < height; ++y)
        {
            distances[y * width + x] = line[y];
        }
    }
    line.resize(width);
    for (std::size_t y = 0; y < height; ++y)
    {
        const auto row = distances.begin() + std::ptrdiff_t(y * width);
        std::copy_n(row, width, line.begin());
        LineDistances(line);
        std::transform(line.begin(), line.end(), row,
                       [](double squared) { return std::sqrt(squared); });
    }
    return distances;
}

/** A box of a picture's pixels. */
struct Extent
{
    unsigned left;
    unsigned top;
    unsigned width;
    unsigned height;
};

/** The box round a picture's pixels that are not transparent; empty when there are none. */
Extent VisibleExtent(const Picture &picture)
{
    unsigned left = picture.width;
    unsigned top = picture.height;
    unsigned right = 0;
    unsigned bottom = 0;
    for (unsigned y = 0; y < picture.height; ++y)
    {
        for (unsigned x = 0; x < picture.width; ++x)
        {
            if (picture.rgba[(std::size_t{y} * picture.width + x) * 4 + 3] != 0)
            {
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x + 1);
                bottom = std::max(bottom, y + 1);
            }
        }
    }
    return right > left ? Extent{left, top, right - left, bottom - top} : Extent{0, 0, 0, 0};
}

/** The cloud on a canvas's samples, in cells round it, and each cell's distance to its edge. */
struct CloudCells
{
    // The sample the cells start at, along each side, and how many there are.
    long left = 0;
    long top = 0;
    std::size_t width = 0;
    std::size_t height = 0;
    std::vector<bool> inside;
    // In samples: an inside cell's distance to the nearest outside one, and the other way round.
    std::vector<double> depth;
    std::vector<double> reach;

    /** The cell of a canvas sample; -1 for one past the cells, which is outside the cloud. */
    long Cell(long x, long y) const
    {
        x -= left;
        y -= top;
        return x < 0 || y < 0 || x >= long(width) || y >= long(height) ? -1 : y * long(width) + x;
    }
};

/**
 * Puts the cloud on a folder drawn on the canvas: its share of the folder's width, in the middle
 * of it, and in the middle of the folder's body under the tab, a little lower.
 * @param height the folder's height on the canvas
 * @param scale the canvas's pixels for a pixel of the system's folder
 */
CloudCells PlaceCloud(const FolderIcon &icon, double height, double scale)
{
    const double width = icon.width * kCloudShare;
    const double cloudScale = width / (kCloudRight - kCloudLeft);
    const double cloudHeight = (kBottom - kCloudTop) * cloudScale;
    const double left = icon.left + (icon.width - width) / 2;
    const double bodyTop = icon.top + kTabHeight * scale;
    const double top =
        bodyTop + (icon.top + height - bodyTop - cloudHeight) / 2 + kCloudDrop * scale;
    // From the tail's tip, past the body's extent, with room round it all for the outer rim and
    // a sample more.
    const double tipLeft = left + (kTip - kCloudLeft) * cloudScale;
    const double margin = (kRim + 1) * scale;
    CloudCells cells;
    cells.left = long(std::floor((tipLeft - margin) * kSamples));
    cells.top = long(std::floor((top - margin) * kSamples));
    cells.width = std::size_t(std::ceil((left + width - tipLeft + 2 * margin) * kSamples)) + 1;
    cells.height = std::size_t(std::ceil((cloudHeight + 2 * margin) * kSamples)) + 1;
    cells.inside.resize(cells.width * cells.height);
    for (std::size_t y = 0; y < cells.height; ++y)
    {
        for (std::size_t x = 0; x < cells.width; ++x)
        {
            const double canvasX = (double(cells.left + long(x)) + 0.5) / kSamples;
            const double canvasY = (double(cells.top + long(y)) + 0.5) / kSamples;
            cells.inside[y * cells.width + x] = InCloud((canvasX - left) / cloudScale + kCloudLeft,
                                                        (canvasY - top) / cloudScale + kCloudTop);
        }
    }
    cells.depth = DistancesTo(cells.inside, cells.width, cells.height, false);
    cells.reach = DistancesTo(cells.inside, cells.width, cells.height, true);
    return cells;
}

/**
 * Turns a folder sample's grey and alpha into the cloud's or a rim's where they are.
 * @param cell the sample's cell of the cloud's (CloudCells::Cell)
 * @param rim the rims' width in samples
 */
void PutCloudOn(const CloudCells &cloud, long cell, CloudLook look, double rim, unsigned char &grey,
                unsigned char &alpha)
{
    if (cell < 0)
    {
        return;
    }
    if (!cloud.inside[std::size_t(cell)])
    {
        if (cloud.reach[std::size_t(cell)] < rim)
        {
            grey = kRimGrey;
            alpha = kRimAlpha;
        }
        return;
    }
    if (look == CloudLook::Cut)
    {
        alpha = 0;
        return;
    }
    grey = cloud.depth[std::size_t(cell)] < rim ? kLipGrey : kPressedGrey;
    alpha = kPressedAlpha;
}

/**
 * A file of the storage's, as the C reader reads it: ReadRcoPart(), AllocateRcoPart() and
 * ReleaseRcoPart() are its rco_source (rco_image.h).
 */
struct RcoFile
{
    const LocalStorage *storage;
    std::string path;
};

int ReadRcoPart(void *file, std::uint32_t offset, void *buffer, std::uint32_t bytes)
{
    const RcoFile &rco = *static_cast<const RcoFile *>(file);
    std::string part;
    if (!rco.storage->ReadPart(rco.path, offset, bytes, part) || part.size() != bytes)
    {
        return 0;
    }
    std::copy(part.begin(), part.end(), static_cast<char *>(buffer));
    return 1;
}

void *AllocateRcoPart(std::uint32_t bytes)
{
    return std::malloc(bytes);
}

void ReleaseRcoPart(void *block)
{
    std::free(block);
}
} // namespace

bool ReadRcoPicture(const LocalStorage &storage, const std::string &rco, const std::string &label,
                    Picture &picture)
{
    RcoFile file{&storage, rco};
    const rco_source source = {ReadRcoPart, AllocateRcoPart, ReleaseRcoPart, &file};
    const char *const labels[] = {label.c_str()};
    rco_image image;
    if (rco_image_read(&source, labels, 1, &image) != 1)
    {
        return false;
    }
    picture.width = image.width;
    picture.height = image.height;
    const std::size_t row = std::size_t{image.width} * 4;
    picture.rgba.resize(row * image.height);
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        std::copy_n(image.pixels + std::size_t{y} * image.pitch, row,
                    picture.rgba.begin() + std::ptrdiff_t(y * row));
    }
    rco_image_free(&source, &image, 1);
    return true;
}

Picture DrawFolderIcon(const Picture &folder, const FolderIcon &icon)
{
    const Extent extent = VisibleExtent(folder);
    const double scale = icon.width / extent.width;
    const CloudCells cloud = PlaceCloud(icon, extent.height * scale, scale);
    const double rim = kRim * scale * kSamples;
    Picture picture;
    picture.width = icon.side;
    picture.height = icon.side;
    picture.rgba.assign(std::size_t{icon.side} * icon.side * 4, 0);
    for (unsigned y = 0; y < icon.side; ++y)
    {
        for (unsigned x = 0; x < icon.side; ++x)
        {
            // The samples' alpha, and their grey premultiplied by it: the edges blend so.
            double grey = 0;
            double alpha = 0;
            for (int sy = 0; sy < kSamples; ++sy)
            {
                for (int sx = 0; sx < kSamples; ++sx)
                {
                    const long sampleX = long(x) * kSamples + sx;
                    const long sampleY = long(y) * kSamples + sy;
                    const double folderX =
                        ((sampleX + 0.5) / kSamples - icon.left) / scale + extent.left;
                    const double folderY =
                        ((sampleY + 0.5) / kSamples - icon.top) / scale + extent.top;
                    if (folderX < extent.left || folderY < extent.top ||
                        folderX >= extent.left + extent.width ||
                        folderY >= extent.top + extent.height)
                    {
                        continue;
                    }
                    const unsigned char *texel =
                        &folder.rgba[(std::size_t(folderY) * folder.width + std::size_t(folderX)) *
                                     4];
                    // The system's folder is grey: its red stands for all three.
                    unsigned char sampleGrey = texel[0];
                    unsigned char sampleAlpha = texel[3];
                    if (sampleAlpha != 0)
                    {
                        PutCloudOn(cloud, cloud.Cell(sampleX, sampleY), icon.cloud, rim, sampleGrey,
                                   sampleAlpha);
                    }
                    grey += double(sampleGrey) * sampleAlpha;
                    alpha += sampleAlpha;
                }
            }
            unsigned char *pixel = &picture.rgba[(std::size_t{y} * icon.side + x) * 4];
            const unsigned char shade = alpha > 0 ? RoundedByte(grey / alpha) : 0;
            pixel[0] = pixel[1] = pixel[2] = shade;
            pixel[3] = RoundedByte(alpha / (kSamples * kSamples));
        }
    }
    return picture;
}

namespace
{
/** Writes a picture's file unless it is so already. */
void WriteChanged(LocalStorage &storage, const std::string &file, const std::string &png)
{
    // The pictures' folder in the game data is not there before the first run that writes it.
    storage.MakeDirectory(file.substr(0, file.rfind('/')));
    std::string written;
    if ((!storage.Read(file, written) || written != png) && !storage.Write(file, png))
    {
        debugPrintf("folder icons: %s not written\n", file.c_str());
    }
}

/** Puts the package's picture where the drawn one goes. */
void PutPackagePicture(LocalStorage &storage, const FolderIcon &icon)
{
    std::string png;
    if (!storage.Read(icon.packageFile, png))
    {
        debugPrintf("folder icons: %s not readable\n", icon.packageFile.c_str());
        return;
    }
    WriteChanged(storage, icon.file, png);
}
} // namespace

void MakeFolderIcons(LocalStorage &storage, const std::string &rco, const std::string &label,
                     const std::vector<FolderIcon> &icons, const Compress &compress)
{
    Picture folder;
    const bool drawable =
        ReadRcoPicture(storage, rco, label, folder) && VisibleExtent(folder).width != 0;
    if (!drawable)
    {
        debugPrintf("folder icons: no folder texture in %s\n", rco.c_str());
    }
    for (const FolderIcon &icon : icons)
    {
        const std::string png =
            drawable ? EncodePng(DrawFolderIcon(folder, icon), compress) : std::string();
        if (png.empty())
        {
            PutPackagePicture(storage, icon);
        }
        else
        {
            WriteChanged(storage, icon.file, png);
        }
    }
}

namespace
{
/**
 * A file's size and time as a line of the stamp.
 * @param line receives it
 * @return false when the file's status cannot be read
 */
bool StampLine(const LocalStorage &storage, const std::string &path, std::string &line)
{
    FileStatus status;
    if (!storage.Status(path, status))
    {
        return false;
    }
    line = std::to_string(status.size) + ' ' +
           std::to_string(static_cast<long long>(status.modified)) + '\n';
    return true;
}
} // namespace

void RefreshFolderIcons(LocalStorage &storage, const std::string &rco, const std::string &label,
                        const std::vector<FolderIcon> &icons, const Compress &compress,
                        const FolderIconStamp &stamp)
{
    std::string rcoLine;
    std::string programLine;
    const bool stamped =
        StampLine(storage, rco, rcoLine) && StampLine(storage, stamp.program, programLine);
    const std::string now = rcoLine + programLine;
    std::string kept;
    const bool allThere = std::all_of(icons.begin(), icons.end(), [&storage](const FolderIcon &icon)
                                      { return FileExists(storage, icon.file); });
    if (stamped && allThere && storage.Read(stamp.file, kept) && kept == now)
    {
        return;
    }
    MakeFolderIcons(storage, rco, label, icons, compress);
    if (!stamped || !storage.Write(stamp.file, now))
    {
        storage.Remove(stamp.file);
    }
}
