// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "image/Picture.h"
#include "image/Png.h"
#include "sync/LocalStorage.h"

#include <string>
#include <vector>

/** How the cloud shows on a folder picture of the app's. */
enum class CloudLook
{
    /** Cut out of the folder, with a light rim round it. */
    Cut,
    /** Pressed into the folder: fainter than it, with a dark lip inside and a light rim round. */
    Pressed
};

/** A folder picture of the app's, its folder the system's own, as the XMB's group view has it. */
struct FolderIcon
{
    /** The PNG file. */
    std::string file;
    /** The package's own picture, which goes in its place when it cannot be drawn. */
    std::string packageFile;
    /** Its square canvas's side, in pixels. */
    unsigned side;
    /** Where the folder's left edge goes on the canvas, in pixels. */
    double left;
    /** Where the folder's top edge goes on the canvas, in pixels. */
    double top;
    /** How wide the folder is drawn, in pixels; its height follows. */
    double width;
    CloudLook cloud;
};

/**
 * Reads an image of a system RCO file by its label.
 * @param rco the RCO file's path
 * @param label the image's label in the file
 * @param picture receives it
 * @return false when the file has no such image, or not as RGBA or DXT5 pixels
 */
bool ReadRcoPicture(const LocalStorage &storage, const std::string &rco, const std::string &label,
                    Picture &picture);

/**
 * Draws a folder picture: the system's folder, cut to its visible part and scaled into place on
 * the canvas, with the app's cloud on it.
 * @param folder the system's folder texture; it must have visible pixels
 * @param icon the picture's canvas, the folder's place on it and the cloud's look
 * @return the picture, icon.side pixels square
 */
Picture DrawFolderIcon(const Picture &folder, const FolderIcon &icon);

/**
 * Draws the app's folder pictures on the system's folder texture and writes those that are not
 * so already. Without the texture, or a PNG of a picture, the package's own picture is put there
 * instead. When neither can be had, the picture stays as it is.
 * @param rco the system RCO the texture is in
 * @param label the texture's label there
 * @param icons the pictures to make
 * @param compress makes the PNGs' zlib streams
 */
void MakeFolderIcons(LocalStorage &storage, const std::string &rco, const std::string &label,
                     const std::vector<FolderIcon> &icons, const Compress &compress);

/** What tells whether the folder pictures are to be made again, and where that is kept. */
struct FolderIconStamp
{
    /** The app's program: a new version of the app may draw them otherwise. */
    std::string program;
    /** The stamp's file, beside the pictures. */
    std::string file;
};

/**
 * Makes the folder pictures as MakeFolderIcons() does, unless the stamp says they were made from
 * the same system RCO and the same app program, by their sizes and times, and every picture is
 * there: drawing them takes a third of a second, which most starts need not spend. The stamp is
 * kept once they are made; a file whose status cannot be read keeps none, so they are made each
 * time.
 * @param rco the system RCO the texture is in
 * @param label the texture's label there
 * @param icons the pictures to make
 * @param compress makes the PNGs' zlib streams
 * @param stamp the app's program and the stamp's file
 */
void RefreshFolderIcons(LocalStorage &storage, const std::string &rco, const std::string &label,
                        const std::vector<FolderIcon> &icons, const Compress &compress,
                        const FolderIconStamp &stamp);
