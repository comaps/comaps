#include "editor/xml_feature.hpp"

#include "editor/feature_type_to_osm.hpp"
#include "editor/keys_to_remove.hpp"

#include "indexer/classificator.hpp"
#include "indexer/editable_map_object.hpp"
#include "indexer/feature_data.hpp"
#include "indexer/feature_decl.hpp"
#include "indexer/ftypes_matcher.hpp"
#include "indexer/osm_element.hpp"
#include "indexer/types_mapping.hpp"

#include "geometry/latlon.hpp"
#include "geometry/mercator.hpp"

#include "i18n/string_utf8_multilang.hpp"

#include "base/logging.hpp"
#include "base/macros.hpp"
#include "base/stl_helpers.hpp"
#include "base/timer.hpp"

#include <array>
#include <boost/regex.hpp>
#include <sstream>
#include <string>

namespace editor
{
using std::string, std::string_view;

namespace
{
constexpr char const * kTimestamp = "timestamp";
constexpr char const * kId = "id";
constexpr char const * kIndex = "mwm_file_index";
constexpr char const * kUploadTimestamp = "upload_timestamp";
constexpr char const * kUploadStatus = "upload_status";
constexpr char const * kUploadError = "upload_error";

string_view constexpr kHouseNumber = "addr:housenumber";
string_view constexpr kCuisine = "cuisine";
string_view constexpr kDietVegetarian = "diet:vegetarian";
string_view constexpr kDietVegan = "diet:vegan";
string_view constexpr kVegetarian = "vegetarian";
string_view constexpr kVegan = "vegan";
string_view constexpr kVegetarianOnly = "vegetarian_only";
string_view constexpr kVeganOnly = "vegan_only";
string_view constexpr kYes = "yes";
string_view constexpr kOnly = "only";

constexpr char const * kUnknownType = "unknown";
constexpr char const * kNodeType = "node";
constexpr char const * kWayType = "way";
constexpr char const * kRelationType = "relation";

string_view constexpr kColon = ":";

pugi::xml_node FindTag(pugi::xml_document const & document, string_view k)
{
  string key = "//tag[@k='";
  key.append(k).append("']");
  return document.select_node(key.data()).node();
}

ms::LatLon GetLatLonFromNode(pugi::xml_node const & node)
{
  ms::LatLon ll;
  if (!strings::to_double(node.attribute("lat").value(), ll.m_lat))
    MYTHROW(editor::NoLatLon, ("Can't parse lat attribute:", string(node.attribute("lat").value())));
  if (!strings::to_double(node.attribute("lon").value(), ll.m_lon))
    MYTHROW(editor::NoLatLon, ("Can't parse lon attribute:", string(node.attribute("lon").value())));
  return ll;
}

m2::PointD GetMercatorPointFromNode(pugi::xml_node const & node)
{
  m2::PointD p;
  if (!strings::to_double(node.attribute("x").value(), p.x))
    MYTHROW(editor::NoXY, ("Can't parse x attribute: " + string(node.attribute("x").value())));
  if (!strings::to_double(node.attribute("y").value(), p.y))
    MYTHROW(editor::NoXY, ("Can't parse y attribute: " + string(node.attribute("y").value())));
  return p;
}

void ValidateElement(pugi::xml_node const & nodeOrWay)
{
  using editor::XMLFeature;

  if (!nodeOrWay)
    MYTHROW(editor::InvalidXML, ("Document has no valid root element."));

  auto const type = XMLFeature::StringToType(nodeOrWay.name());

  if (type == XMLFeature::Type::Unknown)
    MYTHROW(editor::InvalidXML, ("XMLFeature does not support root tag", nodeOrWay.name()));

  if (type == XMLFeature::Type::Node)
    UNUSED_VALUE(GetLatLonFromNode(nodeOrWay));

  if (!nodeOrWay.attribute(kTimestamp))
    MYTHROW(editor::NoTimestamp, ("Node has no timestamp attribute"));
}
}  // namespace

XMLFeature::XMLFeature(Type const type)
{
  ASSERT_NOT_EQUAL(type, Type::Unknown, ());

  m_document.append_child(TypeToString(type).c_str());
}

XMLFeature::XMLFeature(string const & xml)
{
  m_document.load_string(xml.data());
  ValidateElement(GetRootNode());
}

XMLFeature::XMLFeature(pugi::xml_document const & xml)
{
  m_document.reset(xml);
  ValidateElement(GetRootNode());
}

XMLFeature::XMLFeature(pugi::xml_node const & xml)
{
  m_document.reset();
  m_document.append_copy(xml);
  ValidateElement(GetRootNode());
}

XMLFeature::XMLFeature(XMLFeature const & feature)
{
  m_document.reset(feature.m_document);
  // Don't validate feature: it should already be validated.
}

XMLFeature & XMLFeature::operator=(XMLFeature const & feature)
{
  m_document.reset(feature.m_document);
  // Don't validate feature: it should already be validated.
  return *this;
}

bool XMLFeature::operator==(XMLFeature const & other) const
{
  return ToOSMString() == other.ToOSMString();
}

std::vector<XMLFeature> XMLFeature::FromOSM(string const & osmXml)
{
  pugi::xml_document doc;
  if (doc.load_string(osmXml.data()).status != pugi::status_ok)
    MYTHROW(editor::InvalidXML, ("Not valid XML:", osmXml));

  std::vector<XMLFeature> features;
  for (auto const & n : doc.child("osm").children())
    if (StringToType(n.name()) != Type::Unknown)
      features.emplace_back(n);
  return features;
}

XMLFeature::Type XMLFeature::GetType() const
{
  return StringToType(GetRootNode().name());
}

string XMLFeature::GetTypeString() const
{
  return GetRootNode().name();
}

std::string XMLFeature::GetOSMIdString() const
{
  return GetRootNode().attribute(kId).value();
}

void XMLFeature::Save(std::ostream & ost) const
{
  m_document.save(ost, "  ");
}

string XMLFeature::ToOSMString() const
{
  std::ostringstream ost;
  // Ugly way to wrap into <osm>..</osm> tags.
  // Unfortunately, pugi xml library doesn't allow to insert documents into other documents.
  ost << "<?xml version=\"1.0\"?>\n";
  ost << "<osm>\n";
  m_document.save(ost, "  ", pugi::format_no_declaration | pugi::format_indent);
  ost << "</osm>\n";
  return ost.str();
}

m2::PointD XMLFeature::GetMercatorCenter() const
{
  return mercator::FromLatLon(GetLatLonFromNode(GetRootNode()));
}

ms::LatLon XMLFeature::GetCenter() const
{
  ASSERT_EQUAL(GetType(), Type::Node, ());
  return GetLatLonFromNode(GetRootNode());
}

void XMLFeature::SetCenter(ms::LatLon const & ll)
{
  ASSERT_EQUAL(GetType(), Type::Node, ());
  SetAttribute("lat", strings::to_string_dac(ll.m_lat, kLatLonTolerance));
  SetAttribute("lon", strings::to_string_dac(ll.m_lon, kLatLonTolerance));
}

void XMLFeature::SetCenter(m2::PointD const & mercatorCenter)
{
  SetCenter(mercator::ToLatLon(mercatorCenter));
}

std::vector<m2::PointD> XMLFeature::GetGeometry() const
{
  ASSERT_NOT_EQUAL(GetType(), Type::Unknown, ());
  ASSERT_NOT_EQUAL(GetType(), Type::Node, ());
  std::vector<m2::PointD> geometry;
  for (auto const & xCenter : GetRootNode().select_nodes("nd"))
  {
    ASSERT(xCenter.node(), ("no nd attribute."));
    geometry.emplace_back(GetMercatorPointFromNode(xCenter.node()));
  }
  return geometry;
}

string XMLFeature::GetName(std::string_view lang) const
{
  ASSERT_EQUAL(kDefaultLang, localisation::ConvertLanguageIndexToLanguageCode(localisation::kDefaultNameIndex), ());
  ASSERT_EQUAL(kIntlLang, localisation::ConvertLanguageIndexToLanguageCode(localisation::kInternationalNameIndex), ());
  ASSERT_EQUAL(kAltLang, localisation::ConvertLanguageIndexToLanguageCode(localisation::kAlternativeNameIndex), ());
  ASSERT_EQUAL(kOldLang, localisation::ConvertLanguageIndexToLanguageCode(localisation::kOldNameIndex), ());
  if (lang == kIntlLang)
    return GetTagValue(kIntlName);
  if (lang == kAltLang)
    return GetTagValue(kAltName);
  if (lang == kOldLang)
    return GetTagValue(kOldName);
  if (lang == kDefaultLang || lang.empty())
    return GetTagValue(kDefaultName);
  return GetTagValue(std::string{kDefaultName}.append(kColon).append(lang));
  // return GetTagValue(suffix.insert(0, kDefaultName));
}

string XMLFeature::GetName(uint8_t const langCode) const
{
  return GetName(localisation::ConvertLanguageIndexToLanguageCode(langCode));
}

void XMLFeature::SetName(string_view name)
{
  SetName(kDefaultLang, name);
}

void XMLFeature::SetName(string_view lang, string_view name)
{
  if (lang == kIntlLang)
    SetTagValue(kIntlName, name);
  else if (lang == kAltLang)
    SetTagValue(kAltName, name);
  else if (lang == kOldLang)
    SetTagValue(kOldName, name);
  else if (lang == kDefaultLang || lang.empty())
    SetTagValue(kDefaultName, name);
  else
    SetTagValue(std::string{kDefaultName}.append(kColon).append(lang), name);
}

void XMLFeature::SetName(uint8_t const langCode, string_view name)
{
  SetName(localisation::ConvertLanguageIndexToLanguageCode(langCode), name);
}

string XMLFeature::GetHouse() const
{
  return GetTagValue(kHouseNumber);
}

void XMLFeature::SetHouse(string const & house)
{
  SetTagValue(kHouseNumber, house);
}

/// https://github.com/organicmaps/organicmaps/issues/1118
/// @todo Make full diet:xxx support.
/// @{
string XMLFeature::GetCuisine() const
{
  auto res = GetTagValue(kCuisine);
  auto const appendCuisine = [&res](std::string_view s)
  {
    if (!res.empty())
      res += ';';
    res += s;
  };

  auto const appendDiet =
      [this, &appendCuisine](std::string_view key, std::string_view yesValue, std::string_view onlyValue)
  {
    auto const value = GetTagValue(key);
    if (value == kOnly)
      appendCuisine(onlyValue);
    else if (value == kYes)
      appendCuisine(yesValue);
  };

  appendDiet(kDietVegan, kVegan, kVeganOnly);
  appendDiet(kDietVegetarian, kVegetarian, kVegetarianOnly);
  return res;
}

void XMLFeature::SetCuisine(string cuisine)
{
  std::string_view vegan;
  std::string_view vegetarian;
  std::vector<std::string> others;
  strings::Tokenize(cuisine, ";", [&](std::string_view token)
  {
    if (token == kVeganOnly)
      vegan = kOnly;
    else if (token == kVegan)
    {
      if (vegan != kOnly)
        vegan = kYes;
    }
    else if (token == kVegetarianOnly)
      vegetarian = kOnly;
    else if (token == kVegetarian)
    {
      if (vegetarian != kOnly)
        vegetarian = kYes;
    }
    else
      others.emplace_back(token);
  });

  if (!vegan.empty())
    SetTagValue(kDietVegan, vegan);
  else
    RemoveTag(kDietVegan);

  if (!vegetarian.empty())
    SetTagValue(kDietVegetarian, vegetarian);
  else
    RemoveTag(kDietVegetarian);

  cuisine = strings::JoinStrings(others, ";");
  if (!cuisine.empty())
    SetTagValue(kCuisine, cuisine);
  else
    RemoveTag(kCuisine);
}
/// @}

time_t XMLFeature::GetModificationTime() const
{
  return base::StringToTimestamp(GetRootNode().attribute(kTimestamp).value());
}

void XMLFeature::SetModificationTime(time_t const time)
{
  SetAttribute(kTimestamp, base::TimestampToString(time));
}

uint32_t XMLFeature::GetMWMFeatureIndex() const
{
  // Always cast to uint32_t to avoid warnings on different platforms.
  return static_cast<uint32_t>(GetRootNode().attribute(kIndex).as_uint(0));
}

void XMLFeature::SetMWMFeatureIndex(uint32_t index)
{
  SetAttribute(kIndex, strings::to_string(index));
}

time_t XMLFeature::GetUploadTime() const
{
  return base::StringToTimestamp(GetRootNode().attribute(kUploadTimestamp).value());
}

void XMLFeature::SetUploadTime(time_t const time)
{
  SetAttribute(kUploadTimestamp, base::TimestampToString(time));
}

string XMLFeature::GetUploadStatus() const
{
  return GetRootNode().attribute(kUploadStatus).value();
}

void XMLFeature::SetUploadStatus(string const & status)
{
  SetAttribute(kUploadStatus, status);
}

string XMLFeature::GetUploadError() const
{
  return GetRootNode().attribute(kUploadError).value();
}

void XMLFeature::SetUploadError(string const & error)
{
  SetAttribute(kUploadError, error);
}

osm::EditJournal XMLFeature::GetEditJournal() const
{
  // debug print
  std::ostringstream ost;
  Save(ost);
  LOG(LDEBUG, ("Parsing XMLFeature:\n", ost.str()));

  auto readEditJournalList = [](pugi::xml_node & xmlNode, osm::EditJournal & journal, bool isHistory)
  {
    auto getAttribute = [](pugi::xml_node & xmlNode, std::string_view attribute)
    {
      pugi::xml_attribute xmlValue = xmlNode.attribute(attribute.data());
      if (xmlValue.empty())
        MYTHROW(editor::InvalidJournalEntry, ("JournalEntry does not contain attribute: ", attribute));

      return xmlValue.value();
    };

    for (auto xmlEntry = xmlNode.child("entry"); xmlEntry; xmlEntry = xmlEntry.next_sibling("entry"))
    {
      osm::JournalEntry entry;

      // JournalEntryType
      std::string strEntryType = getAttribute(xmlEntry, "type");
      std::optional<osm::JournalEntryType> entryType = osm::EditJournal::TypeFromString(strEntryType);
      if (!entryType)
        MYTHROW(editor::InvalidJournalEntry, ("Invalid JournalEntryType:", strEntryType));
      entry.journalEntryType = *entryType;

      // Timestamp
      std::string strTimestamp = getAttribute(xmlEntry, "timestamp");
      entry.timestamp = base::StringToTimestamp(strTimestamp);
      if (entry.timestamp == base::INVALID_TIME_STAMP)
        MYTHROW(editor::InvalidJournalEntry, ("Invalid Timestamp:", strTimestamp));

      // Data
      auto xmlData = xmlEntry.child("data");
      if (!xmlData)
        MYTHROW(editor::InvalidJournalEntry, ("No Data item"));

      switch (entry.journalEntryType)
      {
      case osm::JournalEntryType::TagModification:
      {
        osm::TagModData tagModData;

        tagModData.key = getAttribute(xmlData, "key");
        if (tagModData.key.empty())
          MYTHROW(editor::InvalidJournalEntry, ("Empty key in TagModData"));
        tagModData.old_value = getAttribute(xmlData, "old_value");
        tagModData.new_value = getAttribute(xmlData, "new_value");

        entry.data = tagModData;
        break;
      }
      case osm::JournalEntryType::ObjectCreated:
      {
        osm::ObjCreateData objCreateData;

        // Feature Type
        std::string strType = getAttribute(xmlData, "type");
        if (strType.empty())
          MYTHROW(editor::InvalidJournalEntry, ("Feature type is empty"));
        objCreateData.type = classif().GetTypeByReadableObjectName(strType);
        if (objCreateData.type == IndexAndTypeMapping::INVALID_TYPE)
          MYTHROW(editor::InvalidJournalEntry, ("Invalid Feature Type:", strType));

        // GeomType
        std::string strGeomType = getAttribute(xmlData, "geomType");
        objCreateData.geomType = feature::TypeFromString(strGeomType);
        if (objCreateData.geomType != feature::GeomType::Point)
          MYTHROW(editor::InvalidJournalEntry, ("Invalid geomType (only point features are supported):", strGeomType));

        // Mercator
        objCreateData.mercator = mercator::FromLatLon(GetLatLonFromNode(xmlData));

        entry.data = objCreateData;
        break;
      }
      case osm::JournalEntryType::LegacyObject:
      {
        osm::LegacyObjData legacyObjData;
        legacyObjData.version = getAttribute(xmlData, "version");
        entry.data = legacyObjData;
        break;
      }
      case osm::JournalEntryType::BusinessReplacement:
      {
        osm::BusinessReplacementData businessReplacementData;

        // Old Feature Type
        std::string old_strType = getAttribute(xmlData, "old_type");
        if (old_strType.empty())
          MYTHROW(editor::InvalidJournalEntry, ("Old Feature type is empty"));
        businessReplacementData.old_type = classif().GetTypeByReadableObjectName(old_strType);
        if (businessReplacementData.old_type == IndexAndTypeMapping::INVALID_TYPE)
          MYTHROW(editor::InvalidJournalEntry, ("Invalid old Feature Type:", old_strType));

        // New Feature Type
        std::string new_strType = getAttribute(xmlData, "new_type");
        if (new_strType.empty())
          MYTHROW(editor::InvalidJournalEntry, ("New Feature type is empty"));
        businessReplacementData.new_type = classif().GetTypeByReadableObjectName(new_strType);
        if (businessReplacementData.new_type == IndexAndTypeMapping::INVALID_TYPE)
          MYTHROW(editor::InvalidJournalEntry, ("Invalid new Feature Type:", new_strType));

        entry.data = businessReplacementData;
        break;
      }
      }
      if (isHistory)
        journal.AddJournalHistoryEntry(entry);
      else
        journal.AddJournalEntry(entry);
    }
  };

  osm::EditJournal journal = osm::EditJournal();

  auto xmlJournal = GetRootNode().child("journal");
  if (xmlJournal)
    readEditJournalList(xmlJournal, journal, false);
  else
  {
    // Mark as Legacy Object
    osm::LegacyObjData legacyObjData = {"1.0"};
    time_t timestamp = time(nullptr);
    journal.AddJournalEntry({osm::JournalEntryType::LegacyObject, timestamp, legacyObjData});
    journal.AddJournalHistoryEntry({osm::JournalEntryType::LegacyObject, timestamp, std::move(legacyObjData)});
  }

  auto xmlJournalHistory = GetRootNode().child("journalHistory");
  readEditJournalList(xmlJournalHistory, journal, true);

  return journal;
}

void XMLFeature::SetEditJournal(osm::EditJournal const & journal)
{
  LOG(LDEBUG, ("Saving Journal:\n", journal.JournalToString()));

  auto const insertEditJournalList = [](pugi::xml_node & xmlNode, std::list<osm::JournalEntry> const & journalList)
  {
    xmlNode.append_attribute("version") = "1.0";
    for (osm::JournalEntry const & entry : journalList)
    {
      auto xmlEntry = xmlNode.append_child("entry");
      xmlEntry.append_attribute("type") = osm::EditJournal::ToString(entry.journalEntryType).data();
      xmlEntry.append_attribute("timestamp") = base::TimestampToString(entry.timestamp).data();

      auto xmlData = xmlEntry.append_child("data");
      switch (entry.journalEntryType)
      {
      case osm::JournalEntryType::TagModification:
      {
        osm::TagModData const & tagModData = std::get<osm::TagModData>(entry.data);
        xmlData.append_attribute("key") = tagModData.key.data();
        xmlData.append_attribute("old_value") = tagModData.old_value.data();
        xmlData.append_attribute("new_value") = tagModData.new_value.data();
        break;
      }
      case osm::JournalEntryType::ObjectCreated:
      {
        osm::ObjCreateData const & objCreateData = std::get<osm::ObjCreateData>(entry.data);
        xmlData.append_attribute("type") = classif().GetReadableObjectName(objCreateData.type).data();
        xmlData.append_attribute("geomType") = ToString(objCreateData.geomType).data();
        ms::LatLon ll = mercator::ToLatLon(objCreateData.mercator);
        xmlData.append_attribute("lat") = strings::to_string_dac(ll.m_lat, kLatLonTolerance).data();
        xmlData.append_attribute("lon") = strings::to_string_dac(ll.m_lon, kLatLonTolerance).data();
        break;
      }
      case osm::JournalEntryType::LegacyObject:
      {
        osm::LegacyObjData const & legacyObjData = std::get<osm::LegacyObjData>(entry.data);
        xmlData.append_attribute("version") = legacyObjData.version.data();
        break;
      }
      case osm::JournalEntryType::BusinessReplacement:
      {
        osm::BusinessReplacementData const & businessReplacementData =
            std::get<osm::BusinessReplacementData>(entry.data);
        xmlData.append_attribute("old_type") = classif().GetReadableObjectName(businessReplacementData.old_type).data();
        xmlData.append_attribute("new_type") = classif().GetReadableObjectName(businessReplacementData.new_type).data();
        break;
      }
      }
    }
  };

  auto xmlJournal = GetRootNode().append_child("journal");
  insertEditJournalList(xmlJournal, journal.GetJournal());

  auto xmlJournalHistory = GetRootNode().append_child("journalHistory");
  insertEditJournalList(xmlJournalHistory, journal.GetJournalHistory());
}

bool XMLFeature::HasAnyTags() const
{
  return GetRootNode().child("tag");
}

bool XMLFeature::HasTag(string_view key) const
{
  return FindTag(m_document, key);
}

bool XMLFeature::HasAttribute(string_view key) const
{
  return GetRootNode().attribute(key.data());
}

bool XMLFeature::HasKey(string_view key) const
{
  return HasTag(key) || HasAttribute(key);
}

string XMLFeature::GetTagValue(string_view key) const
{
  auto const tag = FindTag(m_document, key);
  return tag.attribute("v").value();
}

void XMLFeature::SetTagValue(string_view key, string_view value)
{
  strings::Trim(value);
  auto tag = FindTag(m_document, key);
  if (!tag)
  {
    tag = GetRootNode().append_child("tag");
    tag.append_attribute("k").set_value(key.data(), key.size());
    tag.append_attribute("v").set_value(value.data(), value.size());
  }
  else
  {
    tag.attribute("v").set_value(value.data(), value.size());
  }
}

void XMLFeature::RemoveTag(string_view key)
{
  auto tag = FindTag(m_document, key);
  if (tag)
    GetRootNode().remove_child(tag);
}

void XMLFeature::SetOSMTagsForType(uint32_t type)
{
  if (ftypes::IsAddressChecker::Instance()(type))
  {
    // Addresses don't have a category tag
    return;
  }

  std::vector<OsmElement::Tag> const & osmTags = GetOSMTranslator().OsmTagsFromType(type);

  for (auto const & osmTag : osmTags)
    SetTagValue(osmTag.m_key, osmTag.m_value);
}

void XMLFeature::UpdateOSMTag(std::string_view key, std::string_view value)
{
  // TODO(mgsergio): Get these alt tags from the config.
  base::StringIL const alternativeTags[] = {{"phone", "contact:phone", "contact:mobile", "mobile"},
                                            {"website", "contact:website", "url"},
                                            {"fax", "contact:fax"},
                                            {"email", "contact:email"},
                                            {"addr:housenumber", "contact:housenumber"},
                                            {"addr:street", "contact:street"},
                                            {"addr:postcode", "contact:postcode"}};

  // Avoid duplication for similar alternative osm tags.
  for (auto const & alt : alternativeTags)
  {
    auto it = alt.begin();
    ASSERT(it != alt.end(), ());
    if (key == *it)
    {
      for (auto const & tag : alt)
      {
        // Reuse already existing tag if it's present.
        if (HasTag(tag))
        {
          if (value.empty())
            RemoveTag(tag);
          else
            SetTagValue(tag, value);
          return;
        }
      }
    }
  }
  if (value.empty())
    RemoveTag(key);
  else
    SetTagValue(key, value);
}

void XMLFeature::OSMBusinessReplacement(uint32_t old_type, uint32_t new_type)
{
  std::string name = GetTagValue("name");

  // Remove OSM tags using the list from keys_to_remove.hpp
  static boost::regex const regex([]
  {
    std::string regexPattern;

    for (auto const & key : kKeysToRemove)
    {
      if (!regexPattern.empty())
        regexPattern.append("|");
      regexPattern.append(key);
    }
    return regexPattern;
  }());

  ForEachTag([this](std::string_view key, std::string_view /*value*/)
  {
    if (boost::regex_match(key.begin(), key.end(), regex))
      RemoveTag(key);
  });

  if (classif().GetReadableObjectName(new_type) == "disusedbusiness")
  {
    // Mark as 'disused'
    string const strOldType = classif().GetReadableObjectName(old_type);
    strings::SimpleTokenizer iter(strOldType, "-");
    string_view const key = *iter;
    if (++iter)
      SetTagValue("disused:" + std::string(key), *iter);
    else
      SetTagValue("disused:" + std::string(key), "yes");

    if (!name.empty())
      SetTagValue("old_name", name);
  }
  else
  {
    // Add new category tag
    ASSERT_FAIL("Only marking places as 'disused' is implemented yet. Wrong new_type: " +
                classif().GetReadableObjectName(new_type));
  }
}

string XMLFeature::GetAttribute(string const & key) const
{
  return GetRootNode().attribute(key.data()).value();
}

void XMLFeature::SetAttribute(string const & key, string const & value)
{
  auto node = HasAttribute(key) ? GetRootNode().attribute(key.data()) : GetRootNode().append_attribute(key.data());

  node.set_value(value.data());
}

pugi::xml_node const XMLFeature::GetRootNode() const
{
  return m_document.first_child();
}

pugi::xml_node XMLFeature::GetRootNode()
{
  return m_document.first_child();
}

bool XMLFeature::AttachToParentNode(pugi::xml_node parent) const
{
  return !parent.append_copy(GetRootNode()).empty();
}

// static
string XMLFeature::TypeToString(Type type)
{
  switch (type)
  {
  case Type::Unknown: return kUnknownType;
  case Type::Node: return kNodeType;
  case Type::Way: return kWayType;
  case Type::Relation: return kRelationType;
  }
  UNREACHABLE();
}

// static
XMLFeature::Type XMLFeature::StringToType(string const & type)
{
  if (type == kNodeType)
    return Type::Node;
  if (type == kWayType)
    return Type::Way;
  if (type == kRelationType)
    return Type::Relation;

  return Type::Unknown;
}

XMLFeature ToXML(osm::EditableMapObject const & object, bool serializeType)
{
  bool const isPoint = object.GetGeomType() == feature::GeomType::Point;
  XMLFeature toFeature(isPoint ? XMLFeature::Type::Node : XMLFeature::Type::Way);

  if (isPoint)
  {
    toFeature.SetCenter(object.GetMercator());
  }
  else
  {
    auto const & triangles = object.GetTriangesAsPoints();
    toFeature.SetGeometry(begin(triangles), end(triangles));
  }

  if (serializeType)
  {
    feature::TypesHolder types = object.GetTypes();
    types.SortBySpec();
    ASSERT(!types.Empty(), ("Feature does not have a type"));
    uint32_t mainType = types.front();
    toFeature.SetOSMTagsForType(mainType);
  }

  object.GetNameMultilang().ForEach([&toFeature](uint8_t const & lang, string_view name)
  { toFeature.SetName(lang, name); });

  string const & house = object.GetHouseNumber();
  if (!house.empty())
    toFeature.SetHouse(house);

  auto const cuisines = object.GetCuisines();
  if (!cuisines.empty())
  {
    auto const cuisineStr = strings::JoinStrings(cuisines, ";");
    toFeature.SetCuisine(cuisineStr);
  }

  object.ForEachMetadataItem([&toFeature](string_view tag, string_view value) { toFeature.SetTagValue(tag, value); });

  return toFeature;
}

XMLFeature TypeToXML(uint32_t type, feature::GeomType geomType, m2::PointD mercator)
{
  ASSERT(geomType == feature::GeomType::Point, ("Only point features can be added"));
  XMLFeature toFeature(XMLFeature::Type::Node);
  toFeature.SetCenter(mercator);

  toFeature.SetOSMTagsForType(type);

  return toFeature;
}

string DebugPrint(XMLFeature const & feature)
{
  std::ostringstream ost;
  feature.Save(ost);
  return ost.str();
}

string DebugPrint(XMLFeature::Type const type)
{
  return XMLFeature::TypeToString(type);
}
}  // namespace editor
