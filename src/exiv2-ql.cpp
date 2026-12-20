// SPDX-License-Identifier: GPL-2.0-or-later
// QuickLook ImageViewer's C interface to the Windows Exiv2 DLL.

#include <exiv2/easyaccess.hpp>
#include <exiv2/image.hpp>
#include <exiv2/preview.hpp>
#include <exiv2/tags.hpp>

#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace {
Exiv2::Image::UniquePtr readImage(const wchar_t* file) {
  if (!file || !*file)
    return nullptr;
  auto image = Exiv2::ImageFactory::open(file);
  if (image)
    image->readMetadata();
  return image;
}

int32_t imageOrientation(const Exiv2::ExifData& data) {
  const auto tag = data.findKey(Exiv2::ExifKey("Exif.Image.Orientation"));
  if (tag == data.end() || !tag->count())
    return 1;

  const auto value = tag->toInt64();
  return value >= 1 && value <= 8 ? static_cast<int32_t>(value) : 1;
}

// Keys and labels are fixed by MetaProvider. Only the text comes from the image.
void appendXml(std::ostream& xml, std::string_view key, std::string_view label, std::string_view value) {
  xml << "  <" << key << " Label=\"" << label << "\">";
  for (const char c : value) {
    if (c == '&')
      xml << "&amp;";
    else if (c == '<')
      xml << "&lt;";
    else if (c == '>')
      xml << "&gt;";
    else if (static_cast<unsigned char>(c) >= 0x20 || c == '\t' || c == '\r' || c == '\n')
      xml << c;
  }
  xml << "</" << key << ">\n";
}

std::string formatXml(const Exiv2::Image& image) {
  const auto& data = image.exifData();
  auto width = image.pixelWidth();
  auto height = image.pixelHeight();
  if (imageOrientation(data) >= 5)
    std::swap(width, height);

  std::ostringstream xml;
  xml << "<Exif>\n";
  appendXml(xml, "_.MIME", "MIME Type", image.mimeType());
  appendXml(xml, "_.Size.Width", "Image Width", std::to_string(width));
  appendXml(xml, "_.Size.Height", "Image Height", std::to_string(height));

  if (!data.empty()) {
    const auto appendTag = [&](std::string_view key, std::string_view label, Exiv2::ExifData::const_iterator tag) {
      appendXml(xml, key, label, tag == data.end() ? "" : tag->print(&data));
    };
    const auto exposure = Exiv2::exposureTime(data);
    const auto aperture = Exiv2::fNumber(data);
    appendTag("Exif.Image.Make", "Camera make", Exiv2::make(data));
    appendTag("Exif.Image.Model", "Camera model", Exiv2::model(data));
    appendTag("Exif.Photo.LensModel", "Lens model", Exiv2::lensName(data));
    appendTag("Exif.Image.DateTimeOriginal", "Image timestamp", Exiv2::dateTimeOriginal(data));
    appendTag("Exif.Photo.ExposureTime", "Exposure time",
              exposure == data.end() ? Exiv2::shutterSpeedValue(data) : exposure);
    appendTag("Exif.Photo.ApertureValue", "Aperture", aperture == data.end() ? Exiv2::apertureValue(data) : aperture);
    appendTag("Exif.Photo.ExposureBiasValue", "Exposure bias", Exiv2::exposureBiasValue(data));
    appendTag("Exif.Photo.Flash", "Flash", Exiv2::flash(data));
    appendTag("Exif._.FlashBias", "Flash bias", Exiv2::flashBias(data));
    appendTag("Exif.Photo.FocalLength", "Focal length", Exiv2::focalLength(data));
    const auto focal35 = data.findKey(Exiv2::ExifKey("Exif.Photo.FocalLengthIn35mmFilm"));
    if (focal35 != data.end())
      appendTag("Exif.Photo.FocalLengthIn35mmFilm", "Focal length (35 mm eq.)", focal35);
    appendTag("Exif.Photo.SubjectDistance", "Subject distance", Exiv2::subjectDistance(data));
    appendTag("Exif.Photo.ISOSpeedRatings", "ISO speed", Exiv2::isoSpeed(data));
    appendTag("Exif.Photo.ExposureProgram", "Exposure mode", Exiv2::exposureMode(data));
    appendTag("Exif.Photo.MeteringMode", "Metering mode", Exiv2::meteringMode(data));
    appendTag("Exif._.Macro", "Macro mode", Exiv2::macroMode(data));
    appendTag("Exif._.Quality", "Image quality", Exiv2::imageQuality(data));
    appendTag("Exif._.WhiteBalance", "White balance", Exiv2::whiteBalance(data));
    appendTag("Exif.Image.Orientation", "Orientation", data.findKey(Exiv2::ExifKey("Exif.Image.Orientation")));
  }

  xml << "</Exif>\n";
  return xml.str();
}
}  // namespace

// A null buffer queries the byte count. GetExif also writes a trailing NUL
// that is not included in its return value.
extern "C" EXIV2API int32_t __cdecl GetExif(const wchar_t* file, char* buffer) noexcept try {
  const auto image = readImage(file);
  if (!image)
    return -1;

  const auto xml = formatXml(*image);
  if (xml.size() >= INT32_MAX)
    return -1;
  if (buffer)
    std::memcpy(buffer, xml.c_str(), xml.size() + 1);
  return static_cast<int32_t>(xml.size());
} catch (...) {
  return -1;
}

extern "C" EXIV2API int32_t __cdecl GetOrientation(const wchar_t* file) noexcept try {
  const auto image = readImage(file);
  return image ? imageOrientation(image->exifData()) : 1;
} catch (...) {
  return 1;
}

extern "C" EXIV2API int32_t __cdecl GetThumbnail(const wchar_t* file, uint8_t* buffer) noexcept try {
  const auto image = readImage(file);
  if (!image)
    return -1;

  const Exiv2::PreviewManager manager(*image);
  const auto previews = manager.getPreviewProperties();
  if (previews.empty())
    return -1;

  // Prefer the tallest preview with a short edge up to 1920, falling back to the smallest.
  auto selected = previews.begin();
  for (auto it = previews.begin(); it != previews.end(); ++it) {
    if (it->height_ >= selected->height_ && (it->height_ <= 1920 || it->width_ <= 1920))
      selected = it;
  }

  const auto size = selected->size_;
  if (size == 0 || size > INT32_MAX)
    return -1;
  if (buffer) {
    const auto preview = manager.getPreviewImage(*selected);
    if (preview.size() != size || !preview.pData())
      return -1;
    std::memcpy(buffer, preview.pData(), size);
  }
  return static_cast<int32_t>(size);
} catch (...) {
  return -1;
}
