#include "ui/App.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ui
{
    using namespace core;

    static constexpr float kHeader = 27, kFooter = 26, kLineHeight = 18, kPad = 10;

    static constexpr float kBatteryWidth = 22, kBoltWidth = 9;

    void App::layoutStatus()
    {
        const Battery &battery = _status.battery();

        _batteryX = kTopWidth - kPad - (battery.isKnown() ? kBatteryWidth : 0);
        _percentX = _batteryX - (battery.isKnown() && battery.charging ? kBoltWidth + 2 : 0);
        if (battery.percent >= 0)
            _percentX -= _canvas.width(battery.text(), kSmall) + 4;
        _clockX = _percentX - _canvas.width(_status.clock(), kSmall) - (battery.isKnown() ? 8 : 0);
    }

    void App::drawStatus()
    {
        const Battery   &battery = _status.battery();
        const float     height = kHeader - 1, y = 8;

        _canvas.text(_clockX, 0, height, _status.clock(), kSmall, Color::Ink);
        if (!battery.isKnown())
            return;
        _canvas.text(_percentX, 0, height, battery.text(), kSmall, Color::Ink);

        const Color level = battery.charging ? Color::Ok : battery.isLow() ? Color::Warn : Color::Ink;

        _canvas.rect(_batteryX, y, 20, 10, Color::Ink);
        _canvas.rect(_batteryX + 20, y + 3, 2, 4, Color::Ink);
        _canvas.rect(_batteryX + 1, y + 1, 18, 8, Color::Panel);
        _canvas.rect(_batteryX + 2, y + 2, 16.0f * static_cast<float>(battery.fill) / 100, 6, level);
        if (battery.charging)
        {
            const float x = _batteryX - kBoltWidth;

            _canvas.triangle(x + 5, y - 1, x, y + 6, x + 5, y + 6, Color::Ok);
            _canvas.triangle(x + 2, y + 11, x + 7, y + 4, x + 2, y + 4, Color::Ok);
        }
    }

    void App::drawTopHeader(const std::string &title, const std::string &count, bool showStatus)
    {
        const float         right = showStatus ? _clockX - 10 : kTopWidth - kPad;
        const std::string   extra = ellipsize(count, (right - kPad) / 2, _canvas.measure(kSmall));
        const float         countWidth = extra.empty() ? 0 : _canvas.width(extra, kSmall) + 8;
        const std::string   shown = ellipsize(title, right - kPad - countWidth, _canvas.measure(kNormal));

        _canvas.rect(0, 0, kTopWidth, kHeader - 1, Color::Panel);
        _canvas.rect(0, kHeader - 1, kTopWidth, 1, Color::Line);
        _canvas.text(kPad, 0, kHeader - 1, shown, kNormal, Color::Ink);
        _canvas.text(kPad + _canvas.width(shown, kNormal) + 8, 0, kHeader - 1, extra, kSmall, Color::Dim);
        if (showStatus)
            drawStatus();
    }

    void App::drawFooter(float width, const std::string &text)
    {
        _canvas.rect(0, kHeight - kFooter, width, kFooter, Color::Panel);
        _canvas.textFit(kPad, kHeight - kFooter, kFooter, width - kPad * 2, text, kSmall, Color::Dim);
    }

    void App::drawArticle(const Article &article, float top, int visible)
    {
        const int count = static_cast<int>(article.lines.size());

        for (int i = 0; i < visible && article.first + i < count; i++)
        {
            const Line &line = article.lines[static_cast<size_t>(article.first + i)];

            _canvas.text(kPad, top + i * kLineHeight, kLineHeight, line.text, line.scale, line.color);
        }
        if (count > visible)
        {
            const float height = visible * kLineHeight;

            _canvas.rect(kTopWidth - 5, top + height * article.first / count, 3, height * visible / count, Color::Line);
        }
    }

    void App::drawScrollbar(const ListView &list)
    {
        const core::Scroller &view = list.view;

        if (view.maxScroll() <= 0)
            return;

        const float width = view.isBarHeld() ? 8 : 5;

        _canvas.rect(kBottomWidth - width, view.thumbTop(), width, view.thumbHeight(), view.isBarHeld() ? Color::Ink : Color::Dim);
    }

    void App::drawIcon(float x, float y, float size, const Game &game)
    {
        const auto title = _titles.ids.find(game.id);

        if (title == _titles.ids.end() || !_canvas.gameIcon(x, y, size, title->first, title->second))
            _canvas.icon(x, y, size, game.icon);
    }

    float App::drawRowBase(float y, float height, bool selected, const std::string &right, Color rightColor)
    {
        if (selected)
            _canvas.rect(0, y, kBottomWidth, height - 1, Color::Accent);
        _canvas.rect(0, y + height - 1, kBottomWidth, 1, Color::Line);
        _canvas.text(kBottomWidth - kPad, y, height - 1, right, kSmall,
                     selected ? (rightColor == Color::Ok ? Color::OnAccentOk : Color::OnAccentDim) : rightColor, Align::Right);
        return kBottomWidth - kPad - (right.empty() ? 0 : _canvas.width(right, kSmall) + 8);
    }

    void App::drawPluginName(float x, float y, float height, float room, const Plugin &plugin, bool hasBadge, Color color)
    {
        constexpr float     kGap = 6, kBadgeHeight = 15;
        const std::string   badge = tr(plugin.isCautious() ? Str::CautionBadge : Str::Popular);
        const float         badgeWidth = std::ceil(_canvas.width(badge, kSmall)) + 8;
        const std::string   name = ellipsize(starredName(plugin), hasBadge ? room - kGap - badgeWidth : room, _canvas.measure(kNormal));

        if (plugin.isCautious() && color == Color::Ink)
            color = Color::Caution;
        _canvas.text(x, y, height, name, kNormal, color);
        if (!hasBadge)
            return;
        x = std::round(x + _canvas.width(name, kNormal) + kGap);
        y = std::round(y + (height - kBadgeHeight) / 2);
        _canvas.roundRect(x, y, badgeWidth, kBadgeHeight, 3, plugin.isCautious() ? Color::CautionBadge : Color::Badge);
        _canvas.text(x + badgeWidth / 2, y, kBadgeHeight, badge, kSmall, plugin.isCautious() ? Color::OnCautionBadge : Color::OnBadge, Align::Center);
    }

    void App::drawPluginRow(float y, float height, bool selected, const Plugin &plugin, const std::string &right, int rank)
    {
        const float left = rank == 0 ? kPad : kPad + 22;
        const float room = drawRowBase(y, height, selected, right, Color::Dim) - left;

        if (rank != 0)
            _canvas.text(kPad + 16, y, height - 1, std::to_string(rank), kSmall, selected ? Color::OnAccentDim : Color::Dim, Align::Right);
        drawPluginName(left, y, height - 1, room, plugin, plugin.isCautious() || (rank == 0 && plugin.isPopular()), selected ? Color::OnAccent : Color::Ink);
    }

    void App::drawSubTabs(float y, float height, const std::vector<Str> &names, size_t current, float scale)
    {
        const float width = kBottomWidth / static_cast<float>(names.size());

        for (size_t i = 0; i < names.size(); i++)
        {
            const bool  active = i == current;
            const float x = width * static_cast<float>(i);

            _canvas.rect(x, y, width, height - 2, active ? Color::Accent : Color::Panel);
            _canvas.rect(x, y + height - 2, width, 2, active ? Color::OnAccent : Color::Line);
            _canvas.text(x + width / 2, y, height - 2, tr(names[i]), scale, active ? Color::OnAccent : Color::Dim, Align::Center);
        }
    }

    void App::drawRow(float y, float height, bool selected, const std::string &name, const std::string &right, const Game *game,
                      Color nameColor, Color rightColor)
    {
        const float left = game != nullptr ? kPad + 32 + 8 : kPad;
        const float room = drawRowBase(y, height, selected, right, rightColor) - left;

        if (game != nullptr)
            drawIcon(kPad, y + (height - 1 - 32) / 2, 32, *game);

        const Color color = selected ? (nameColor == Color::Ok ? Color::OnAccentOk : nameColor == Color::Dim ? Color::OnAccentDim : Color::OnAccent) : nameColor;

        if (game != nullptr && _canvas.width(name, kNormal) > room)
        {
            const std::vector<std::string>  lines = wrapText(name, room, _canvas.measure(kSmall));
            const float                     lineHeight = 16, top = y + (height - 1 - lineHeight * 2) / 2;

            if (lines.size() == 1)
                _canvas.text(left, y, height - 1, name, kSmall, color);
            else
            {
                _canvas.text(left, top, lineHeight, lines[0], kSmall, color);
                _canvas.textFit(left, top + lineHeight, lineHeight, room, lines.size() > 2 ? lines[1] + "......" + lines[2] : lines[1], kSmall, color);
            }
        }
        else
            _canvas.textFit(left, y, height - 1, room, name, kNormal, color);
    }

    void App::drawGameRows(const std::vector<size_t> &games)
    {
        const ListView &list = _screens.back() == Screen::Search ? _searchList : _homeList;

        for (int i = 0; i < list.count; i++)
        {
            float y;

            if (!list.row(i, y))
                continue;

            const Game &game = _catalog.games[games[static_cast<size_t>(i)]];

            drawRow(y, list.rowHeight, i == list.selected, game.name.shown(),
                    game.plugins.empty() ? countText(game.cheats.size(), Str::TextOne, Str::TextMany) : countText(game.plugins.size(), Str::PluginOne, Str::PluginMany), &game);
        }
        drawScrollbar(list);
    }

    void App::drawButton(float y, const std::string &text, bool primary, float x, float width)
    {
        _canvas.roundRect(x, y, width, 36, 4, primary ? Color::Accent : Color::Line);
        if (!primary)
            _canvas.roundRect(x + 1, y + 1, width - 2, 34, 3, Color::Panel);
        _canvas.text(x + width / 2, y, 36, text, kNormal, primary ? Color::OnAccent : Color::Ink, Align::Center);
    }

    void App::drawEmpty(float top, const std::vector<std::string> &lines)
    {
        for (size_t i = 0; i < lines.size(); i++)
            _canvas.text(kPad, top + static_cast<float>(i) * kLineHeight, kLineHeight, lines[i], kNormal, Color::Dim);
    }

    void App::drawGameSummary(const Game &game, float bottom)
    {
        const float                 left = kPad + 48 + 10;
        std::vector<std::string>    name = wrapText(game.name.shown(), kTopWidth - left - kPad, _canvas.measure(kBig));
        float                       y = kHeader + 8;

        if (name.size() > 2)
        {
            name.resize(2);
            name[1] = ellipsize(name[1] + "......", _canvas.width(name[1], kBig), _canvas.measure(kBig));
        }
        drawIcon(kPad, y, 48, game);
        for (const std::string &line : name)
        {
            _canvas.text(left, y, 26, line, kBig, Color::Ink);
            y += 26;
        }
        _canvas.text(left, y, kLineHeight, (game.plugins.empty() ? "" : countText(game.plugins.size(), Str::SummaryOne, Str::SummaryMany))
                     + (game.cheats.empty() ? "" : (game.plugins.empty() ? "" : "  ") + fill(Str::SummaryTexts, std::to_string(game.cheats.size()))) + (game.isAny() ? "" : "   ID: " + game.titleId), kNormal, Color::Dim);
        y = std::max(y + kLineHeight, kHeader + 8 + 48.0f) + 14;
        for (size_t plugin : game.plugins)
        {
            if (y + kLineHeight > bottom)
                break;
            drawPluginName(kPad, y, kLineHeight, kTopWidth - kPad * 2, _catalog.plugins[plugin], _catalog.plugins[plugin].isCautious() || _catalog.plugins[plugin].isPopular(), Color::Ink);
            y += kLineHeight;
        }
    }

    void App::drawPluginSummary(const Plugin &plugin, const Version &version)
    {
        const float                     width = kTopWidth - kPad * 2;
        const std::vector<std::string>  lines = wrapText(plugin.description.shown(), width, _canvas.measure(kNormal));
        const std::string               date = dateText(plugin.dateOf(version)), numbers = popularityText(plugin);
        const size_t                    count = numbers.empty() ? 6 : 5;
        const float                     dateWidth = _canvas.width(date, kNormal);
        float                           y = kHeader + 8;

        _canvas.textFit(kPad, y, 26, width, starredName(plugin), kBig, Color::Ink);
        y += 26;
        _canvas.textFit(kPad, y, kLineHeight, width - dateWidth - 12, plugin.author.shown().empty() ? "" : fill(Str::By, plugin.author.shown()), kNormal, Color::Dim);
        _canvas.text(kTopWidth - kPad, y, kLineHeight, date, kNormal, Color::Dim, Align::Right);
        y += kLineHeight;
        _canvas.textFit(kPad, y, kLineHeight, width, numbers, kNormal, Color::Ink);
        y += (numbers.empty() ? 0 : kLineHeight) + 8;
        for (size_t i = 0; i < lines.size() && i < count; i++, y += kLineHeight)
            _canvas.text(kPad, y, kLineHeight, i == count - 1 && lines.size() > count ? ellipsize(lines[i] + "......", width, _canvas.measure(kNormal)) : lines[i],
                         kNormal, Color::Ink);
        if (version.isOldFormat())
            _canvas.text(kPad, y + 8, kLineHeight, tr(Str::OldFormat), kNormal, Color::Warn);
    }

    void App::drawHomeTop()
    {
        static constexpr Str kTitles[] = { Str::TabLocal, Str::TabAll, Str::TabRecent, Str::TabInstalled, Str::TabSdCard };

        const size_t games = static_cast<size_t>(std::count_if(_homeGames.begin(), _homeGames.end(), [this](size_t i) { return !_catalog.games[i].isAny(); }));

        drawTopHeader(tr(canSort() && _order == Order::Popular ? Str::TabPopular : canSort() && _order == Order::Favorites ? Str::OrderFavorites : kTitles[static_cast<int>(_tab)]), _tab == Tab::Installed || _tab == Tab::Recent ? countText(tabCount() - updateRows(), Str::PluginOne, Str::PluginMany)
                      : _tab == Tab::SdCard ? countText(_scan.files.size(), Str::FileOne, Str::FileMany) : countText(games, Str::GameOne, Str::GameMany));
        const bool  offline = _offline && _tab != Tab::Installed && _tab != Tab::SdCard;

        if (const InstalledEntry *entry = selectedInstalled())
            drawEntrySummary(*entry, false);
        else if (const FoundPlugin *file = selectedFile())
            drawFileSummary(file->path, file->size);
        else if (const Game *game = selectedHomeGame())
            drawGameSummary(*game, offline ? kHeight - kFooter : kHeight - 4);
        else if (_homeList.count > 0 && isCheatRow(static_cast<size_t>(_homeList.selected)))
            drawCheatRowTop();
        else if (updateRows() != 0)
            drawUpdatesTop();
        else if (_tab == Tab::Recent && !_recent.empty())
            drawRecentTop();
        else if (_tab == Tab::Installed)
            drawEmpty(kHeader + 8, { tr(Str::NothingInstalled) });
        else if (_catalog.plugins.empty())
            drawEmpty(kHeader + 8, { tr(Str::NoCatalog), tr(Str::Reload) });
        else if (_tab == Tab::Recent && _order == Order::Favorites)
            drawEmpty(kHeader + 8, { tr(Str::NoFavorites), tr(Str::FavoritesHint) });
        else if (_tab == Tab::Recent)
            drawEmpty(kHeader + 8, { tr(Str::NoResults) });
        else if (_tab == Tab::Local && !_titles.ok)
            drawEmpty(kHeader + 8, { tr(Str::TitlesUnreadable), tr(Str::AllGamesHint) });
        else
            drawEmpty(kHeader + 8, { tr(Str::NoSupportedGames), tr(Str::AllGamesHint) });
        if (offline)
            drawFooter(kTopWidth, tr(Str::HomeOfflineFooter) + (canSort() ? "" : "  " + tr(Str::Reload)));
        else if (_tab == Tab::SdCard && _scan.incomplete)
            drawFooter(kTopWidth, tr(Str::ScanIncomplete));
    }

    void App::drawUpdatesTop()
    {
        float y = kHeader + 8;

        _canvas.text(kPad, y, 26, tr(Str::UpdateAll), kBig, Color::Ink);
        y += 26 + 4;
        for (const BatchItem &item : _updates)
        {
            if (y + kLineHeight > kHeight - 4)
                break;
            _canvas.textFit(kPad, y, kLineHeight, kTopWidth - kPad * 2, batchName(item) + "  " + item.current + " -> " + item.next, kNormal, Color::Ink);
            y += kLineHeight;
        }
    }

    void App::drawEntrySummary(const InstalledEntry &entry, bool isMissing)
    {
        const float         width = kTopWidth - kPad * 2;
        const InstalledFile *file = entry.plugin();
        PluginFileName      name;
        float               y = kHeader + 8;

        _canvas.textFit(kPad, y, 26, width, pluginName(entry.id, entry.name), kBig, Color::Ink);
        y += 26;
        _canvas.textFit(kPad, y, kLineHeight, width, gameName(entry.titleId, entry.gameName), kNormal, Color::Ink);
        y += kLineHeight;
        for (const std::string &line : wrapText(file == nullptr ? placeText(entry.titleId) : shownPath(_installer.layout().target(file->path)), width, _canvas.measure(kNormal)))
        {
            if (y > 130)
                break;
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Dim);
            y += kLineHeight;
        }
        _canvas.textFit(kPad, y, kLineHeight, width, fill(Str::InstalledVersion, entry.version), kNormal, Color::Ink);
        y += kLineHeight;
        if (isMissing)
            _canvas.text(kPad, y, kLineHeight, tr(Str::FileNotFound), kNormal, Color::Warn);
        else if (file != nullptr && splitPluginPath("/" + file->path, name))
            _canvas.text(kPad, y, kLineHeight, tr(name.isDisabled() ? Str::Disabled : Str::Enabled), kNormal, name.isDisabled() ? Color::Warn : Color::Ink);
        y += kLineHeight + 8;
        if (const Version *update = findUpdate(_catalog, entry.id, entry.titleId, entry.version))
            _canvas.textFit(kPad, y, kLineHeight, width, fill(Str::UpdateAvailable, update->name), kNormal, Color::Ok);
    }

    void App::drawFileSummary(const std::string &path, uint32_t size)
    {
        const float             width = kTopWidth - kPad * 2;
        const InstalledEntry    *owner = _installer.ownerOf(path);
        const KnownFile         *known = knownFile(path);
        const BatchItem         *update = fileUpdate(path);
        PluginFileName          file;
        std::string             titleId;
        float                   y = kHeader + 8;

        splitPluginPath(path, file);

        const PluginPlace place = placeOf(file, _installer.layout().plugins, titleId);

        _canvas.textFit(kPad, y, 26, width, file.base, kBig, Color::Ink);
        y += 26;
        for (const std::string &line : wrapText(shownPath(path), width, _canvas.measure(kNormal)))
        {
            if (y > 112)
                break;
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Dim);
            y += kLineHeight;
        }
        if (place == PluginPlace::Game || place == PluginPlace::AnyGame)
            _canvas.textFit(kPad, y, kLineHeight, width, gameName(titleId, titleId), kNormal, Color::Ink);
        else
            _canvas.textFit(kPad, y, kLineHeight, width, tr(place == PluginPlace::Outside ? Str::NotInPlugins : Str::NotLoadedHere), kNormal, Color::Warn);
        y += kLineHeight;
        _canvas.text(kPad, y, kLineHeight, fill(Str::FileSize, sizeText(size)), kNormal, Color::Ink);
        y += kLineHeight;
        if (file.isDisabled())
            _canvas.text(kPad, y, kLineHeight, tr(Str::Disabled), kNormal, Color::Warn);
        else if (place == PluginPlace::Game || place == PluginPlace::AnyGame)
            _canvas.text(kPad, y, kLineHeight, tr(Str::Enabled), kNormal, Color::Ink);
        y += kLineHeight;
        if (owner != nullptr)
            _canvas.textFit(kPad, y, kLineHeight, width, fill(Str::InstalledAs, pluginName(owner->id, owner->name) + "  " + owner->version), kNormal, Color::Ink);
        else if (known != nullptr)
            _canvas.textFit(kPad, y, kLineHeight, width, fill(Str::InstalledVersion, pluginName(update != nullptr ? update->id : known->matches.front().id, "") + "  "
                            + (update != nullptr ? update->current : known->matches.front().version)), kNormal, Color::Ink);
        y += kLineHeight;
        if (update != nullptr)
            _canvas.textFit(kPad, y, kLineHeight, width, fill(Str::UpdateAvailable, update->next), kNormal, Color::Ok);
    }

    void App::drawTabs()
    {
        static constexpr Str    kNames[kTabCount] = { Str::ShortLocal, Str::ShortAll, Str::ShortRecent, Str::ShortInstalled, Str::ShortSdCard };
        const float             width = kBottomWidth / kTabCount;

        for (int i = 0; i < kTabCount; i++)
        {
            const bool  active = i == static_cast<int>(_tab);
            const float x = width * static_cast<float>(i);

            _canvas.rect(x, 0, width, kTabHeight, active ? Color::Accent : Color::Panel);
            _canvas.rect(x, active ? kTabHeight - 3 : kTabHeight - 1, width, active ? 3 : 1, active ? Color::OnAccent : Color::Line);
            if (i > 0)
                _canvas.rect(x, 0, 1, kTabHeight, Color::Line);
            _canvas.text(x + width / 2, 1, kTabHeight - 2, tr(kNames[i]), kSmall, active ? Color::OnAccent : Color::Dim, Align::Center);
        }

        const float hint = 0.38f;

        if (_updateCount != 0)
        {
            const std::string   count = std::to_string(std::min<size_t>(_updateCount, 99));
            const float         badge = std::max(13.0f, std::ceil(_canvas.width(count, hint)) + 6);
            const float         right = width * static_cast<float>(static_cast<int>(Tab::Installed) + 1) - 2;

            _canvas.roundRect(right - badge, 0, badge, 10, 3, Color::Badge);
            _canvas.text(right - badge / 2, 0, 10, count, hint, Color::OnBadge, Align::Center);
        }

        if (_canvas.width(tr(kNames[0]), kSmall) < width - 26)
            _canvas.text(4, 0, kTabHeight - 2, "L", hint, _tab == Tab::Local ? Color::OnAccentDim : Color::Dim);
        if (_canvas.width(tr(kNames[kTabCount - 1]), kSmall) < width - 26)
            _canvas.text(kBottomWidth - 4, 0, kTabHeight - 2, "R", hint, _tab == Tab::SdCard ? Color::OnAccentDim : Color::Dim, Align::Right);
    }

    void App::drawHomeBottom()
    {
        if (_tab == Tab::Local || _tab == Tab::All)
        {
            drawGameRows(_homeGames);
            drawTabs();
            drawFooter(kBottomWidth, tr(Str::HomeFooter));
            return;
        }

        for (int i = 0; i < _homeList.count; i++)
        {
            const size_t    index = static_cast<size_t>(i);
            PluginFileName  file;
            std::string     right, titleId;
            float           y;

            if (!_homeList.row(i, y))
                continue;
            if (_tab == Tab::Recent)
            {
                const Plugin &plugin = _catalog.plugins[_recent[index].plugin];

                drawPluginRow(y, _homeList.rowHeight, i == _homeList.selected, plugin, _order == Order::Popular ? downloadsText(plugin) : dateText(_recent[index].date),
                              _order == Order::Popular ? i + 1 : 0);
                continue;
            }
            if (index < updateRows())
            {
                drawRow(y, _homeList.rowHeight, i == _homeList.selected, tr(Str::UpdateAll), countText(_updates.size(), Str::PluginOne, Str::PluginMany), nullptr, Color::Ok, Color::Ok);
                continue;
            }
            if (_tab == Tab::Installed)
            {
                const InstalledEntry    &entry = _installer.db().entries[index - updateRows()];
                const InstalledFile     *plugin = entry.plugin();
                const bool              update = findUpdate(_catalog, entry.id, entry.titleId, entry.version) != nullptr;
                const bool              disabled = plugin != nullptr && splitPluginPath("/" + plugin->path, file) && file.isDisabled();

                right = update ? tr(Str::UpdateMark) : disabled ? tr(Str::Disabled) : ellipsize(gameName(entry.titleId, entry.gameName), 120, _canvas.measure(kSmall));
                drawRow(y, _homeList.rowHeight, i == _homeList.selected, pluginName(entry.id, entry.name), right, nullptr,
                        disabled ? Color::Dim : Color::Ink, update ? Color::Ok : Color::Dim);
                continue;
            }
            if (isCheatRow(index))
            {
                drawRow(y, _homeList.rowHeight, i == _homeList.selected, tr(Str::CheatManage), "");
                continue;
            }

            const std::string   &path = _scan.files[index - headRows()].path;
            const bool          update = fileUpdate(path) != nullptr;

            splitPluginPath(path, file);
            placeOf(file, _installer.layout().plugins, titleId);
            if (update)
                right = tr(Str::UpdateMark);
            else if (file.isDisabled())
                right = tr(Str::Disabled);
            else if (!titleId.empty())
                right = ellipsize(gameName(titleId, ""), 120, _canvas.measure(kSmall));
            drawRow(y, _homeList.rowHeight, i == _homeList.selected, file.base, right, nullptr, file.isDisabled() ? Color::Dim : Color::Ink, update ? Color::Ok : Color::Dim);
        }
        drawScrollbar(_homeList);
        drawTabs();
        if (canSort())
            drawSubTabs(kTabHeight, kOrderHeight, _hasPopular ? std::vector<Str> { Str::OrderNew, Str::OrderPopular, Str::OrderFavorites }
                        : std::vector<Str> { Str::OrderNew, Str::OrderFavorites }, currentOrder(), kSmall);
        drawFooter(kBottomWidth, tr(canSort() ? Str::RecentFooter : _tab == Tab::Recent ? Str::HomeFooter : _tab == Tab::SdCard ? (selectedFile() == nullptr ? Str::UpdateScanFooter : Str::SdCardFooter) : selectedInstalled() == nullptr && !_updates.empty() ? Str::FooterSelect : Str::InstalledFooter));
    }

    void App::drawActionsTop()
    {
        const InstalledEntry *entry = _target.isEntry ? _installer.find(_target.id, _target.titleId) : nullptr;

        drawTopHeader(tr(Str::Actions), "");
        if (entry != nullptr)
            drawEntrySummary(*entry, !_target.isFound);
        else
            drawFileSummary(_target.path, _target.size);
    }

    void App::drawActionsBottom()
    {
        for (int i = 0; i < _actionList.count; i++)
        {
            float   y;
            Str     name = Str::Details;

            if (!_actionList.row(i, y))
                continue;
            switch (_actions[static_cast<size_t>(i)])
            {
                case Action::Update:    name = Str::LumaUpdate; break;
                case Action::Details:   name = Str::Details; break;
                case Action::Rename:    name = Str::Rename; break;
                case Action::Enable:    name = Str::Enable; break;
                case Action::Disable:   name = Str::Disable; break;
                case Action::Choose:    name = Str::ChoosePlugin; break;
                case Action::Diagnose:  name = Str::Diagnose; break;
                case Action::Delete:    name = Str::Delete; break;
                case Action::Remove:    name = Str::Remove; break;
            }
            drawRow(y, _actionList.rowHeight, i == _actionList.selected, tr(name), "");
        }
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    void App::drawPluginsTop()
    {
        const Game &game = _catalog.games[_game];

        if (_showsCheats)
        {
            drawCheatListTop();
            return;
        }
        drawTopHeader(game.name.shown(), countText(game.plugins.size(), Str::PluginOne, Str::PluginMany));
        if (_pluginList.count > 0)
        {
            const Plugin &plugin = _catalog.plugins[game.plugins[static_cast<size_t>(_pluginList.selected)]];

            drawPluginSummary(plugin, plugin.versions[plugin.defaultVersion(_game)]);
        }
    }

    void App::drawPluginsBottom()
    {
        const Game &game = _catalog.games[_game];

        if (_showsCheats)
            drawCheatListBottom();
        for (int i = 0; i < _pluginList.count && !_showsCheats; i++)
        {
            const Plugin    &plugin = _catalog.plugins[game.plugins[static_cast<size_t>(i)]];
            float           y;

            if (_pluginList.row(i, y))
                drawPluginRow(y, _pluginList.rowHeight, i == _pluginList.selected, plugin, downloadsText(plugin));
        }
        drawScrollbar(_pluginList);
        _canvas.rect(0, 0, kBottomWidth, 28, Color::Panel);
        _canvas.rect(0, 28, kBottomWidth, 1, Color::Line);
        drawIcon(kPad, 4, 20, game);
        _canvas.textFit(kPad + 30, 0, 28, kBottomWidth - kPad * 2 - 30, game.name.shown(), kNormal, Color::Ink);
        if (!game.cheats.empty())
        {
            if (game.plugins.empty())
                drawSubTabs(29, kOrderHeight, { Str::TabCheats }, 0, kNormal);
            else
                drawSubTabs(29, kOrderHeight, { Str::TabPlugins, Str::TabCheats }, _showsCheats ? 1 : 0, kNormal);
        }
        drawFooter(kBottomWidth, tr(!_showsCheats && canChoose() && !game.isAny() ? Str::PluginsChooseFooter : game.cheats.empty() || game.plugins.empty() ? Str::PluginsFooter : Str::PluginsTabsFooter));
    }

    void App::drawSearchTop()
    {
        const float width = kTopWidth - kPad * 2;

        drawTopHeader(tr(_searchPlugins ? Str::SearchPlugins : Str::SearchGames), _searchPlugins ? countText(_found.size(), Str::PluginOne, Str::PluginMany) : countText(_found.size(), Str::GameOne, Str::GameMany));
        if (_searchPlugins && !_found.empty())
        {
            const Plugin    &plugin = _catalog.plugins[_found[static_cast<size_t>(_searchList.selected)]];
            std::string     games;

            for (size_t game : plugin.games)
                games += (games.empty() ? "" : tr(Str::ListSeparator)) + _catalog.games[game].name.shown();
            _canvas.textFit(kPad, kHeader + 8, 26, width, plugin.name.shown(), kBig, Color::Ink);

            const std::vector<std::string> lines = wrapText(games, width, _canvas.measure(kNormal));

            for (size_t i = 0; i < lines.size() && i < 7; i++)
                _canvas.text(kPad, kHeader + 34 + static_cast<float>(i) * kLineHeight, kLineHeight, lines[i], kNormal, Color::Dim);
        }
        else
        {
            _canvas.textFit(kPad, kHeader + 8, 26, width, fill(Str::Quoted, _query), kBig, Color::Ink);
            _canvas.text(kPad, kHeader + 34, kLineHeight, tr(_found.empty() ? Str::NoResults : Str::SearchHelp), kNormal, Color::Dim);
        }
        drawFooter(kTopWidth, tr(_searchPlugins ? Str::SearchingPlugins : Str::SearchingGames));
    }

    void App::drawSearchBottom()
    {
        if (_searchPlugins)
        {
            for (int i = 0; i < _searchList.count; i++)
            {
                const Plugin    &plugin = _catalog.plugins[_found[static_cast<size_t>(i)]];
                float           y;

                if (_searchList.row(i, y))
                    drawPluginRow(y, _searchList.rowHeight, i == _searchList.selected, plugin, countText(plugin.games.size(), Str::SupportsOne, Str::SupportsMany));
            }
            drawScrollbar(_searchList);
        }
        else
            drawGameRows(_found);

        _canvas.rect(0, 0, kBottomWidth, 72, Color::Back);
        drawSubTabs(0, 32, { Str::GameTitle, Str::PluginName }, _searchPlugins ? 1 : 0, kNormal);
        _canvas.roundRect(kPad, 37, kBottomWidth - kPad * 2, 30, 4, Color::Line);
        _canvas.roundRect(kPad + 1, 38, kBottomWidth - kPad * 2 - 2, 28, 3, Color::Input);
        _canvas.textFit(kPad + 9, 38, 28, kBottomWidth - kPad * 2 - 18, _query, kNormal, Color::Ink);
        drawFooter(kBottomWidth, tr(_searchPlugins ? Str::SearchPluginsFooter : Str::SearchGamesFooter));
    }

    void App::drawDetailTop()
    {
        const Plugin &plugin = _catalog.plugins[_plugin];

        drawTopHeader(starredName(plugin), sizeText(shownVersion().downloadSize));
        drawArticle(_article, kHeader + 8, kDetailLines);
        if (_article.lines.size() > static_cast<size_t>(kDetailLines))
            drawFooter(kTopWidth, tr(Str::FooterScroll));
    }

    void App::drawDetailBottom()
    {
        for (int i = 0; i < _targetList.count; i++)
        {
            float y;

            if (_targetList.row(i, y))
                drawRow(y, _targetList.rowHeight, i == _targetList.selected, _catalog.games[_targets[static_cast<size_t>(i)]].name.shown(), "", nullptr,
                        i == _targetList.selected ? Color::Ok : Color::Ink);
        }
        drawScrollbar(_targetList);
        _canvas.rect(0, 0, kBottomWidth, 26, Color::Panel);
        _canvas.rect(0, 26, kBottomWidth, 1, Color::Line);
        _canvas.text(kPad, 0, 26, tr(Str::InstallFor), kNormal, Color::Ink);
        if (_noTarget)
            _canvas.text(kBottomWidth - kPad, 0, 26, tr(_titles.ok ? Str::NoTargetFound : Str::TargetsUnknown), kSmall, Color::Warn, Align::Right);
        _canvas.rect(0, kHeight - 78, kBottomWidth, 52, Color::Back);
        drawButton(kHeight - 70, tr(Str::DownloadInstall), true, kPad, kMoreX - 8 - kPad);
        drawButton(kHeight - 70, tr(Str::More), false, kMoreX, kBottomWidth - kPad - kMoreX);
        drawFooter(kBottomWidth, tr(_targetList.count > 1 ? Str::DetailFooterGames : Str::DetailFooter));
    }

    void App::drawVersionsTop()
    {
        const Plugin    &plugin = _catalog.plugins[_plugin];
        const Version   &version = plugin.versions[static_cast<size_t>(_versionList.selected)];
        const float     width = kTopWidth - kPad * 2;
        float           y = kHeader + 8;

        drawTopHeader(tr(Str::ChooseVersion), countText(plugin.versions.size(), Str::VersionOne, Str::VersionMany));
        _canvas.textFit(kPad, y, 26, width, plugin.name.shown(), kBig, Color::Ink);
        _canvas.textFit(kPad, y + 26, kLineHeight, width, fill(Str::Current, versionText(shownVersion())), kNormal, Color::Ink);
        y += 26 + kLineHeight + 10;
        _canvas.textFit(kPad, y, kLineHeight, width, versionText(version), kNormal, Color::Ink);
        _canvas.text(kPad, y + kLineHeight, kLineHeight, dateText(version.date) + "  " + sizeText(version.downloadSize), kNormal, Color::Dim);
        y += kLineHeight * 2;
        if (version.isOldFormat())
        {
            _canvas.text(kPad, y, kLineHeight, tr(Str::OldFormat), kNormal, Color::Warn);
            y += kLineHeight;
        }

        std::string games;

        for (size_t game : plugin.gamesOf(version))
            games += (games.empty() ? "" : tr(Str::ListSeparator)) + _catalog.games[game].name.shown();
        for (const std::string &line : wrapText(games, width, _canvas.measure(kNormal)))
        {
            if (y + kLineHeight > kHeight - 4)
                break;
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Dim);
            y += kLineHeight;
        }
    }

    void App::drawVersionsBottom()
    {
        const Plugin &plugin = _catalog.plugins[_plugin];

        for (int i = 0; i < _versionList.count; i++)
        {
            const Version   &version = plugin.versions[static_cast<size_t>(i)];
            float           y;

            if (_versionList.row(i, y))
                drawRow(y, _versionList.rowHeight, i == _versionList.selected, versionText(version),
                        dateText(version.date) + "  " + sizeText(version.downloadSize), nullptr,
                        static_cast<size_t>(i) == _version ? Color::Ok : Color::Ink);
        }
        drawScrollbar(_versionList);
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    static std::string languageName(Language language)
    {
        return tr(language == Language::Japanese ? Str::LanguageJapanese : Str::LanguageEnglish);
    }

    static std::string switchName(bool isOn) { return tr(isOn ? Str::On : Str::Off); }

    void App::drawSettingsTop()
    {
        const auto drawPage = [this](Str title, const std::vector<std::pair<std::string, Color>> &lines)
        {
            float y = kHeader + 34;

            _canvas.text(kPad, kHeader + 8, 26, tr(title), kBig, Color::Ink);
            for (const auto &line : lines)
            {
                _canvas.text(kPad, y, kLineHeight, line.first, kNormal, line.second);
                y += kLineHeight;
            }
        };

        drawTopHeader(tr(Str::Settings), "");
        switch (_settingRows[static_cast<size_t>(_settingList.selected)])
        {
            case SettingRow::Language:
                drawPage(Str::LanguageLabel, { { fill(Str::Current, languageName(_settings.language)), Color::Ink } });
                break;
            case SettingRow::Theme:
                drawPage(Str::ThemeLabel, { { fill(Str::Current, tr(kThemes[_settings.theme].name)), Color::Ink } });
                break;
            case SettingRow::AppStart:
                drawPage(Str::AppStartLabel, { { fill(Str::Current, switchName(_settings.updatesApp)), Color::Ink } });
                break;
            case SettingRow::CatalogUpdate:
                drawPage(Str::CatalogUpdateLabel, { { fill(Str::Current, switchName(_settings.updatesCatalog)), Color::Ink } });
                break;
            case SettingRow::AppUpdate:
                drawPage(Str::AppUpdateLabel, appLines());
                break;
            case SettingRow::SdCheck:
                drawPage(Str::SdCheck, {});
                break;
            case SettingRow::Diagnose:
                drawPage(Str::Diagnose, {});
                break;
            case SettingRow::Request:
                drawPage(Str::RequestPlugin, { { tr(Str::RequestNote), Color::Ink } });
                break;
            case SettingRow::Replies:
                drawPage(Str::Replies, { { tr(Str::RepliesNote), Color::Ink } });
                break;
            case SettingRow::Luma:
            {
                std::vector<std::pair<std::string, Color>> lines = {
                    { _running.isLuma() ? fill(Str::LumaRunning, "Luma3DS " + _running.version()) : tr(Str::LumaNotRunning), Color::Ink } };

                if (_needsRestart)
                    lines.push_back({ tr(Str::RestartNeeded), Color::Warn });
                else if (isNewerThanRunning(_catalog.luma, _running))
                    lines.push_back({ fill(Str::UpdateAvailable, _catalog.luma.version), Color::Warn });
                drawPage(Str::LumaName, lines);
                break;
            }
            case SettingRow::Credits:
                drawPage(Str::Credits, { { "3gxStore(v" STORE_VERSION ") created by Yota", Color::Ink }, { "", Color::Ink },
                                         { tr(Str::Contact), Color::Dim }, { "Discord: yota1430", Color::Ink } });
                break;
        }
    }

    void App::drawSettingsBottom()
    {
        const std::array<std::pair<std::string, std::string>, static_cast<size_t>(SettingRow::Credits) + 1> rows = { {
            { tr(Str::LanguageLabel), languageName(_settings.language) }, { tr(Str::ThemeLabel), tr(kThemes[_settings.theme].name) },
            { tr(Str::AppStartLabel), switchName(_settings.updatesApp) }, { tr(Str::CatalogUpdateLabel), switchName(_settings.updatesCatalog) },
            { tr(Str::AppUpdateLabel), appState() },
            { tr(Str::LumaName), lumaState() }, { tr(Str::SdCheck), "" }, { tr(Str::Diagnose), "" }, { tr(Str::RequestPlugin), "" }, { tr(Str::Replies), "" }, { tr(Str::Credits), "Yota" } } };

        const SettingRow    selected = _settingRows[static_cast<size_t>(_settingList.selected)];
        const bool          isAction = selected == SettingRow::AppUpdate || selected == SettingRow::Luma || selected == SettingRow::SdCheck || selected == SettingRow::Diagnose
                                     || selected == SettingRow::Request || selected == SettingRow::Replies;
        const Str           footer = selected == SettingRow::Credits ? Str::FooterBack : isAction ? Str::FooterSelect : Str::SettingsFooter;

        for (int i = 0; i < _settingList.count; i++)
        {
            const auto  &row = rows[static_cast<size_t>(_settingRows[static_cast<size_t>(i)])];
            float       y;

            if (_settingList.row(i, y))
                drawRow(y, _settingList.rowHeight, i == _settingList.selected, row.first, row.second);
        }
        drawFooter(kBottomWidth, tr(footer));
    }

    void App::drawSwitchTop()
    {
        drawTopHeader(tr(_switchTitle), "");
        _canvas.text(kPad, kHeader + 8, 26, fill(Str::Current, switchName(_settings.*_switchValue)), kBig, Color::Ink);
    }

    void App::drawLanguagesTop()
    {
        drawTopHeader(tr(Str::LanguageLabel), "");
        _canvas.text(kPad, kHeader + 8, 26, fill(Str::Current, languageName(_settings.language)), kBig, Color::Ink);
    }

    void App::drawThemesTop()
    {
        float y = kHeader + 8;

        drawTopHeader(tr(Str::ThemeLabel), "");
        _canvas.text(kPad, y, 26, fill(Str::Current, tr(kThemes[_settings.theme].name)), kBig, Color::Ink);
        y += 26 + 10;
        _canvas.text(kPad, y, kLineHeight, tr(Str::SampleNormal), kNormal, Color::Ink);
        _canvas.text(kPad, y + kLineHeight, kLineHeight, tr(Str::SampleDim), kNormal, Color::Dim);
        _canvas.text(kPad, y + kLineHeight * 2, kLineHeight, tr(Str::SampleWarning), kNormal, Color::Warn);
        _canvas.text(kPad, y + kLineHeight * 3, kLineHeight, tr(Str::SampleSuccess), kNormal, Color::Ok);
    }

    void App::drawChoices(const ListView &list, const std::vector<std::string> &names, size_t current)
    {
        for (int i = 0; i < list.count; i++)
        {
            float y;

            if (list.row(i, y))
                drawRow(y, list.rowHeight, i == list.selected, names[static_cast<size_t>(i)], "", nullptr,
                        static_cast<size_t>(i) == current ? Color::Ok : Color::Ink);
        }
        drawScrollbar(list);
        drawFooter(kBottomWidth, tr(Str::ChoiceFooter));
    }

    static std::string amountText(const ProgressView &view)
    {
        switch (view.unit)
        {
            case Unit::None:
                break;
            case Unit::Bytes:
            case Unit::Download:
                if (view.total != 0)
                    return sizeText(view.done) + " / " + sizeText(view.total);
                return view.done != 0 ? sizeText(view.done) : std::string();
            case Unit::Files:
                if (view.total != 0)
                    return fill(view.total == 1 ? Str::FileOne : Str::FileMany, std::to_string(view.done) + " / " + std::to_string(view.total));
                break;
        }
        return std::string();
    }

    static std::string speedText(uint32_t speed)
    {
        return fill(Str::Speed, speed < 1000 * 1024 ? std::to_string(speed / 1024) + " KB" : sizeText(speed));
    }

    static std::string timeLeftText(uint32_t seconds)
    {
        return seconds < 60 ? fill(Str::SecondsLeft, std::to_string(seconds)) : fill(Str::MinutesLeft, std::to_string((seconds + 59) / 60));
    }

    void App::drawBusy(gfxScreen_t screen)
    {
        const bool cancelling = _transfer.cancel;

        if (screen == GFX_BOTTOM)
        {
            if (_busy.canCancel)
            {
                drawButton(8, tr(cancelling ? Str::Canceling : Str::Cancel), false);
                drawFooter(kBottomWidth, tr(Str::FooterCancel));
            }
            return;
        }

        const ProgressView  &view = _progress;
        const bool          isDownload = view.unit == Unit::Download;
        const float         right = kTopWidth - kPad;
        float               y = kHeader + 8;

        if (_busy.isBatch)
            drawTopHeader(batchName(_batch[_batchIndex]), fill(Str::PluginMany, std::to_string(_batchIndex + 1) + " / " + std::to_string(_batch.size())), false);
        else
            drawTopHeader(_busy.title, "", false);
        _canvas.text(kPad, y, 26, tr(view.label), kBig, Color::Ink);
        y += 26 + 10;
        drawBar(y, view);
        y += 14 + 10;
        _canvas.text(kPad, y, kLineHeight, _busy.isScan ? countText(_scanFolders, Str::FolderOne, Str::FolderMany) + tr(Str::ListSeparator)
                     + countText(_scanFound, Str::PluginOne, Str::PluginMany) : amountText(view), kNormal, Color::Ink);
        if (isDownload && view.isKnown())
            _canvas.text(right, y, kLineHeight, std::to_string(view.percent()) + "%", kNormal, Color::Ink, Align::Right);
        y += kLineHeight;
        if (isDownload)
        {
            if (_rate.speed() != 0)
                _canvas.text(kPad, y, kLineHeight, speedText(_rate.speed()), kNormal, Color::Dim);
            if (_rate.secondsLeft() != 0)
                _canvas.text(right, y, kLineHeight, timeLeftText(_rate.secondsLeft()), kNormal, Color::Dim, Align::Right);
        }
        _canvas.text(kPad, y + kLineHeight + 8, kLineHeight, _busy.note, kNormal, Color::Dim);
        if (isDownload && !cancelling)
            _canvas.dropMark(kTopWidth / 2 - 24 * 0.85f, 170, 0.85f, dropMotion(osGetTime()));
    }

    void App::drawBar(float y, const ProgressView &view)
    {
        const float width = kTopWidth - kPad * 2 - 2, block = width * 0.25f;

        _canvas.rect(kPad, y, width + 2, 14, Color::Line);
        _canvas.rect(kPad + 1, y + 1, width, 12, Color::Panel);
        if (view.isKnown())
            _canvas.rect(kPad + 1, y + 1, width * view.ratio(), 12, Color::Accent);
        else
            _canvas.rect(kPad + 1 + (width - block) * slidePosition(osGetTime()), y + 1, block, 12, Color::Accent);
    }

    void App::drawDialog(gfxScreen_t screen)
    {
        const bool question = !_dialog.accept.empty();

        if (screen == GFX_TOP)
        {
            _canvas.textFit(kPad, 12, 26, kTopWidth - kPad * 2, _dialog.title, kBig, _dialog.titleColor);
            drawArticle(_dialog.body, 46, kDialogLines);
            if (_dialog.body.lines.size() > static_cast<size_t>(kDialogLines))
                drawFooter(kTopWidth, tr(Str::FooterScroll));
            return;
        }

        const bool onAccept = !question || _dialog.focus == DialogButton::Accept;

        drawButton(8, question ? _dialog.accept : tr(Str::Close), onAccept);
        if (question)
            drawButton(52, _dialog.cancel, !onAccept);
        drawFooter(kBottomWidth, !question ? tr(Str::FooterClose) : onAccept ? "A: " + _dialog.accept + "  B: " + _dialog.cancel : "A/B: " + _dialog.cancel);
    }

    void App::draw()
    {
        const Screen screen = _screens.back();

        _canvas.select(GFX_TOP);
        if (_busy.active)
            drawBusy(GFX_TOP);
        else if (_dialog.open)
            drawDialog(GFX_TOP);
        else
            switch (screen)
            {
                case Screen::Home:    drawHomeTop(); break;
                case Screen::Plugins: drawPluginsTop(); break;
                case Screen::Search:  drawSearchTop(); break;
                case Screen::Detail:  drawDetailTop(); break;
                case Screen::Versions: drawVersionsTop(); break;
                case Screen::Settings: drawSettingsTop(); break;
                case Screen::Languages: drawLanguagesTop(); break;
                case Screen::Themes:  drawThemesTop(); break;
                case Screen::Switch:  drawSwitchTop(); break;
                case Screen::Actions: drawActionsTop(); break;
                case Screen::More:    drawMoreTop(); break;
                case Screen::Qr:      drawQrTop(); break;
                case Screen::Choose:  drawChooseTop(); break;
                case Screen::Cheat:   drawCheatTop(); break;
                case Screen::Codes:
                case Screen::CodeText: drawCodesTop(); break;
                case Screen::PlaceCheat: drawPlaceTop(); break;
                case Screen::CheatGames: drawCheatGamesTop(); break;
                case Screen::ManageCheats:
                case Screen::CheatActions: drawManageTop(); break;
            }

        _canvas.select(GFX_BOTTOM);
        if (_busy.active)
            drawBusy(GFX_BOTTOM);
        else if (_dialog.open)
            drawDialog(GFX_BOTTOM);
        else
            switch (screen)
            {
                case Screen::Home:    drawHomeBottom(); break;
                case Screen::Plugins: drawPluginsBottom(); break;
                case Screen::Search:  drawSearchBottom(); break;
                case Screen::Detail:  drawDetailBottom(); break;
                case Screen::Versions: drawVersionsBottom(); break;
                case Screen::Settings: drawSettingsBottom(); break;
                case Screen::Actions: drawActionsBottom(); break;
                case Screen::More:    drawMoreBottom(); break;
                case Screen::Qr:      drawQrBottom(); break;
                case Screen::Choose:  drawChooseBottom(); break;
                case Screen::Cheat:   drawCheatBottom(); break;
                case Screen::Codes:   drawCodesBottom(); break;
                case Screen::CodeText: drawCodeTextBottom(); break;
                case Screen::PlaceCheat: drawPlaceBottom(); break;
                case Screen::ManageCheats: drawManageBottom(); break;
                case Screen::CheatGames: drawCheatGamesBottom(); break;
                case Screen::CheatActions: drawCheatActionsBottom(); break;
                case Screen::Languages: drawChoices(_languageList, { tr(Str::LanguageEnglish), tr(Str::LanguageJapanese) }, static_cast<size_t>(_settings.language)); break;
                case Screen::Switch:  drawChoices(_switchList, { tr(Str::On), tr(Str::Off) }, _settings.*_switchValue ? 0 : 1); break;
                case Screen::Themes:
                {
                    std::vector<std::string> names;

                    for (const Theme &theme : kThemes)
                        names.push_back(tr(theme.name));
                    drawChoices(_themeList, names, _settings.theme);
                    break;
                }
            }
    }
}
