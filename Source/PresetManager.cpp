#include "PresetManager.h"

PresetManager::PresetManager (juce::File base)
    : baseDir (base != juce::File() ? base
                                    : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("LastBarFX"))
{
    loadSettings();
    reloadUserPresets();
}

const TailPreset* PresetManager::find (const juce::String& key) const
{
    const auto name = key.substring (2);
    if (key.startsWith ("u:"))
    {
        for (auto& p : user) if (p.name == name) return &p;
        return nullptr;
    }
    for (auto& p : getFactoryPresets()) if (p.name == name) return &p;
    return nullptr;
}

juce::StringArray PresetManager::allKeys() const
{
    juce::StringArray k;
    for (auto& p : getFactoryPresets()) k.add (keyFor (p));
    for (auto& p : user) k.add (keyFor (p));
    return k;
}

juce::StringArray PresetManager::filter (const Query& q) const
{
    juce::StringArray base;
    switch (q.section)
    {
        case Section::All:        base = allKeys(); break;
        case Section::Favourites: base = favourites; break;
        case Section::Recent:     base = recent; break;
        case Section::User:       for (auto& p : user) base.add (keyFor (p)); break;
    }

    juce::StringArray out;
    for (auto& key : base)
    {
        auto* p = find (key);
        if (p == nullptr || out.contains (key)) continue;
        if (q.genres.size() > 0)
        {
            bool ok = p->isUser && p->genres.isEmpty();     // preset propio sin genero: se ve en todos
            for (auto& g : q.genres) ok = ok || p->genres.contains (g);
            if (! ok) continue;
        }
        if (q.position >= 0 && (int) p->position != q.position) continue;
        if (q.type.isNotEmpty() && ! p->effectTypes().contains (q.type)) continue;
        if (q.search.isNotEmpty())
        {
            const auto hay = p->name + " " + p->genres.joinIntoString (" ") + " " + p->family + " " + p->effectTypes().joinIntoString (" ");
            bool all = true;
            for (auto& word : juce::StringArray::fromTokens (q.search, " ", ""))
                if (word.isNotEmpty() && ! hay.containsIgnoreCase (word)) all = false;
            if (! all) continue;
        }
        out.add (key);
    }
    return out;
}

void PresetManager::toggleFavourite (const juce::String& key)
{
    loadSettings();     // por si otra instancia del plugin cambio la lista
    if (favourites.contains (key)) favourites.removeString (key);
    else if (find (key) != nullptr || key.startsWith ("c:")) favourites.addIfNotAlreadyThere (key);
    saveSettings();
    sendChangeMessage();
}

void PresetManager::addRecent (const juce::String& key)
{
    loadSettings();
    recent.removeString (key);
    recent.insert (0, key);
    while (recent.size() > 12) recent.remove (recent.size() - 1);
    saveSettings();
    sendChangeMessage();
}

juce::String PresetManager::safeFileName (const juce::String& n)
{
    return juce::File::createLegalFileName (n).trim() + ".lbfx";
}

juce::String PresetManager::uniqueName (const juce::String& base) const
{
    auto name = base.trim().isEmpty() ? juce::String ("Mi preset") : base.trim();
    if (find ("u:" + name) == nullptr) return name;
    for (int i = 2;; ++i)
        if (find ("u:" + name + " " + juce::String (i)) == nullptr)
            return name + " " + juce::String (i);
}

juce::String PresetManager::saveUserPreset (const TailPreset& p, bool overwrite)
{
    auto copy = p;
    copy.isUser = true;
    copy.name = overwrite ? p.name.trim() : uniqueName (p.name);
    if (copy.name.isEmpty()) return {};

    auto folder = getPresetFolder();
    folder.createDirectory();
    auto xml = copy.toValueTree().createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (safeFileName (copy.name))))
        return {};
    reloadUserPresets();
    sendChangeMessage();
    return "u:" + copy.name;
}

bool PresetManager::renameUserPreset (const juce::String& key, const juce::String& newName)
{
    auto* p = find (key);
    if (p == nullptr || ! p->isUser || newName.trim().isEmpty()) return false;
    if (newName.trim() != p->name && find ("u:" + newName.trim()) != nullptr) return false;   // ya existe
    auto copy = *p;
    const auto oldKey = key;
    getPresetFolder().getChildFile (safeFileName (p->name)).deleteFile();
    copy.name = newName.trim();
    const auto newKey = saveUserPreset (copy, true);
    for (auto* list : { &favourites, &recent })
    {
        const int i = list->indexOf (oldKey);
        if (i >= 0) list->set (i, newKey);
    }
    saveSettings();
    sendChangeMessage();
    return newKey.isNotEmpty();
}

bool PresetManager::deleteUserPreset (const juce::String& key)
{
    auto* p = find (key);
    if (p == nullptr || ! p->isUser) return false;
    const bool ok = getPresetFolder().getChildFile (safeFileName (p->name)).deleteFile();
    favourites.removeString (key);
    recent.removeString (key);
    saveSettings();
    reloadUserPresets();
    sendChangeMessage();
    return ok;
}

void PresetManager::reloadUserPresets()
{
    user.clear();
    for (auto& f : getPresetFolder().findChildFiles (juce::File::findFiles, false, "*.lbfx"))
        if (auto xml = juce::XmlDocument::parse (f))
        {
            auto p = TailPreset::fromValueTree (juce::ValueTree::fromXml (*xml));
            p.isUser = true;
            if (p.name.isEmpty()) p.name = f.getFileNameWithoutExtension();
            user.push_back (p);
        }
    std::sort (user.begin(), user.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
}

void PresetManager::loadSettings()
{
    favourites.clear(); recent.clear();
    if (auto xml = juce::XmlDocument::parse (baseDir.getChildFile ("settings.xml")))
    {
        favourites.addTokens (xml->getStringAttribute ("favourites"), "\n", "");
        recent.addTokens (xml->getStringAttribute ("recent"), "\n", "");
    }
    favourites.removeEmptyStrings(); favourites.removeDuplicates (false);
    recent.removeEmptyStrings();     recent.removeDuplicates (false);
}

void PresetManager::saveSettings() const
{
    baseDir.createDirectory();
    juce::XmlElement xml ("LastBarFXSettings");
    xml.setAttribute ("favourites", favourites.joinIntoString ("\n"));
    xml.setAttribute ("recent", recent.joinIntoString ("\n"));
    xml.writeTo (baseDir.getChildFile ("settings.xml"));
}
