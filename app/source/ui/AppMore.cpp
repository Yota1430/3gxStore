#include "ui/App.hpp"
#include "core/HiddenText.hpp"
#include "core/ReleaseNotes.hpp"
#include "core/Replies.hpp"
#include "core/SafePath.hpp"

#include <algorithm>

namespace ui
{
    using namespace core;

    static constexpr float kPad = 10, kHeader = 27;

    std::string App::requestPage()
    {
#ifdef REQUEST_URL
        static constexpr HiddenText kUrl(REQUEST_URL);

        return kUrl.show();
#else
        return std::string();
#endif
    }

    std::string App::requestUrl() const
    {
        return requestPage() + (language() == Language::Japanese ? "?lang=ja" : "?lang=en") + (_token.empty() ? "" : "&u=" + requestSender(_token));
    }

    void App::openRequest()
    {
        openQr(tr(Str::RequestPlugin), requestUrl());
        if (!_token.empty() && _settings.repliesSeen.empty())
        {
            _settings.repliesSeen = "0";
            saveSettings();
        }
    }

    void App::loadReplies(bool isManual)
    {
        const std::string   since = isManual ? "" : "?since=" + _settings.repliesSeen;
        Busy                busy;

        busy.title = tr(Str::Replies);
        busy.label = Str::RepliesLoading;
        busy.canCancel = true;
        busy.after = [this, isManual] { showReplies(isManual); };
        startJob(std::move(busy), [this, url = requestPage() + "/api/replies" + since]
        {
            const std::string   path = _installer.layout().temp() + "/replies.part";
            std::string         text;

            _replies = RequestReplies();
            _installer.cleanTemp();
            _sd.progress().begin(Str::RepliesLoading, Unit::Download);
            _netResult = platform::HttpClient().getUnsized(url, path, kMaxRepliesSize, _transfer, ("X-3gx-User: " + _token).c_str());
            if (_netResult.status == platform::NetStatus::Ok)
            {
                if (!_sd.readText(path, text, kMaxRepliesSize))
                    _netResult = { platform::NetStatus::Failed, tr(Str::SdRead) };
                else if (!parseReplies(text, _replies))
                    _netResult = { platform::NetStatus::Failed, tr(Str::LumaBadFile) };
            }
            if (_sd.type(path) == EntryType::File)
                _sd.remove(path);
        });
    }

    void App::showReplies(bool isManual)
    {
        const RequestReplies                        replies = std::move(_replies);
        std::vector<std::pair<std::string, Color>>  lines;
        bool                                        hasReply = false;

        _replies = RequestReplies();
        if (_netResult.status != platform::NetStatus::Ok)
        {
            if (isManual && _netResult.status != platform::NetStatus::Cancelled)
                showMessage(tr(Str::NotesFailed), Color::Warn, { { _netResult.http == 429 ? tr(Str::NotesWait) : _netResult.message, Color::Ink } });
            return;
        }
        for (const RequestThread &thread : replies.threads)
        {
            if (!isManual && thread.replies.empty())
                continue;
            lines.push_back({ (lines.empty() ? "" : "\n") + dateText(thread.date) + "  " + thread.name, Color::Dim });
            for (const Reply &reply : thread.replies)
                lines.push_back({ reply.body, Color::Ink });
            if (thread.replies.empty())
                lines.push_back({ tr(Str::RepliesWaiting), Color::Ink });
            hasReply = hasReply || !thread.replies.empty();
        }
        if (isManual && lines.empty())
            lines.push_back({ tr(Str::RepliesNone), Color::Ink });
        if (hasReply && isLaterReply(replies.latest, _settings.repliesSeen))
        {
            _settings.repliesSeen = replies.latest;
            saveSettings();
        }
        if (!lines.empty())
            showMessage(tr(isManual ? Str::Replies : Str::RepliesNew), Color::Ink, lines);
    }

    std::string App::notesUrl() const
    {
        VersionFiles files;

        if (!loadVersion(_catalog, shownVersion(), platform::kAllowLocalHttp, files))
            return std::string();
        for (const CatalogArchive &archive : files.archives)
            if (const std::string url = releaseApiUrl(archive.url, API_URL); !url.empty())
                return url;
        for (const CatalogFile &file : files.files)
            if (const std::string url = releaseApiUrl(file.url, API_URL); !url.empty())
                return url;
        return std::string();
    }

    void App::openMore()
    {
        _more = { MoreRow::Favorite };
        if (!notesUrl().empty())
            _more.push_back(MoreRow::Notes);
        if (isAllowedUrl(_catalog.plugins[_plugin].source, false))
            _more.push_back(MoreRow::Source);
        _more.push_back(MoreRow::Versions);
        _moreList.place(0, kHeight - 26, 31);
        _moreList.reset(static_cast<int>(_more.size()));
        _screens.push_back(Screen::More);
    }

    void App::updateMore()
    {
        if (_input.pressed(KEY_B | KEY_Y))
            back();
        else if (operateList(_moreList, _input))
            switch (_more[static_cast<size_t>(_moreList.selected)])
            {
                case MoreRow::Favorite:
                    back();
                    toggleFavorite();
                    break;
                case MoreRow::Notes:
                    loadNotes();
                    break;
                case MoreRow::Source:
                    openQr(tr(Str::SourceQr), _catalog.plugins[_plugin].source);
                    break;
                case MoreRow::Versions:
                    back();
                    openVersions();
                    break;
            }
    }

    void App::drawMoreTop()
    {
        const Plugin &plugin = _catalog.plugins[_plugin];

        drawTopHeader(plugin.name.shown(), versionText(shownVersion()));
        drawPluginSummary(plugin, shownVersion());
    }

    void App::drawMoreBottom()
    {
        for (int i = 0; i < _moreList.count; i++)
        {
            const MoreRow   row = _more[static_cast<size_t>(i)];
            float           y;

            if (_moreList.row(i, y))
                drawRow(y, _moreList.rowHeight, i == _moreList.selected,
                        tr(row == MoreRow::Favorite ? (isFavorite(_favorites, _catalog.plugins[_plugin].id) ? Str::RemoveFavorite : Str::AddFavorite)
                           : row == MoreRow::Notes ? Str::WhatsNew : row == MoreRow::Source ? Str::SourceQr : Str::ChooseVersion), "");
        }
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    void App::loadNotes()
    {
        Busy busy;

        busy.title = _catalog.plugins[_plugin].name.shown();
        busy.label = Str::NotesLoading;
        busy.canCancel = true;
        busy.after = [this] { showNotes(); };
        startJob(std::move(busy), [this, url = notesUrl()]
        {
            const std::string   path = _installer.layout().temp() + "/notes.part";
            std::string         text, body;

            _notes.clear();
            _installer.cleanTemp();
            _sd.progress().begin(Str::NotesLoading, Unit::Download);
            _netResult = platform::HttpClient().getUnsized(url, path, kMaxNotesSize, _transfer, "Accept: application/vnd.github+json");
            if (_netResult.status == platform::NetStatus::Ok)
            {
                _sd.progress().begin(Str::NotesLoading, Unit::None);
                if (!_sd.readText(path, text, kMaxNotesSize))
                    _netResult = { platform::NetStatus::Failed, tr(Str::SdRead) };
                else if (!readReleaseBody(text, body))
                    _netResult = { platform::NetStatus::Failed, tr(Str::LumaBadFile) };
                else
                    _notes = plainMarkdown(body);
            }
            if (_sd.type(path) == EntryType::File)
                _sd.remove(path);
        });
    }

    void App::showNotes()
    {
        const Plugin        &plugin = _catalog.plugins[_plugin];
        const std::string   version = plugin.name.shown() + "  " + versionText(shownVersion());

        if (_netResult.status == platform::NetStatus::Cancelled)
            return;
        if (_netResult.status != platform::NetStatus::Ok && _netResult.http != 404)
        {
            const bool isLimited = _netResult.http == 403 || _netResult.http == 429;

            showMessage(tr(Str::NotesFailed), Color::Warn, { { isLimited ? tr(Str::NotesWait) : _netResult.message, Color::Ink } });
            return;
        }
        showMessage(tr(Str::WhatsNew), Color::Ink, { { version, Color::Dim }, { _notes.empty() ? tr(Str::NotesNone) : _notes, Color::Ink } });
        _notes = std::string();
    }

    void App::openQr(const std::string &title, const std::string &url)
    {
        if (!_qr.make(url))
        {
            showMessage(title, Color::Ink, { { url, Color::Ink } });
            return;
        }
        _qrTitle = title;
        _qrLines = wrapText(url, kTopWidth - kPad * 2, _canvas.measure(kSmall));
        _screens.push_back(Screen::Qr);
    }

    void App::updateQr()
    {
        if (_input.pressed(KEY_A | KEY_B) || _input.tappedIn(kPad, 8, kBottomWidth - kPad * 2, 36))
            back();
    }

    void App::drawQrTop()
    {
        constexpr float kLine = 16, kGap = 5;
        const float     textHeight = static_cast<float>(_qrLines.size()) * kLine;
        const int       modules = _qr.size() + QrCode::kQuiet * 2;
        const int       scale = std::max(1, static_cast<int>(kHeight - kHeader - kGap * 3 - textHeight) / modules);
        const float     size = static_cast<float>(modules * scale);
        float           y = kHeader + kGap + size + kGap;

        drawTopHeader(_qrTitle, "");
        _canvas.qr(static_cast<float>(static_cast<int>((kTopWidth - size) / 2)), kHeader + kGap, static_cast<float>(scale), _qr);
        for (const std::string &line : _qrLines)
        {
            _canvas.text(kTopWidth / 2, y, kLine, line, kSmall, Color::Ink, Align::Center);
            y += kLine;
        }
    }

    void App::drawQrBottom()
    {
        drawButton(8, tr(Str::Close), true);
        drawFooter(kBottomWidth, tr(Str::FooterClose));
    }

    void App::drawRecentTop()
    {
        const RecentItem    &item = _recent[static_cast<size_t>(_homeList.selected)];
        const Plugin        &plugin = _catalog.plugins[item.plugin];
        const Version       &version = plugin.versions[item.version];
        const std::string   numbers = popularityText(plugin);
        const float         width = kTopWidth - kPad * 2, line = 18;
        std::string         games;
        float               y = kHeader + 8;

        _canvas.textFit(kPad, y, 26, width, plugin.name.shown(), kBig, Color::Ink);
        y += 26;
        _canvas.textFit(kPad, y, line, width, fill(Str::DetailVersion, versionText(version)) + "  " + dateText(item.date), kNormal, Color::Dim);
        y += line;
        _canvas.textFit(kPad, y, line, width, numbers, kNormal, Color::Ink);
        y += (numbers.empty() ? 0 : line) + 8;
        for (size_t game : plugin.gamesOf(version))
            games += (games.empty() ? "" : tr(Str::ListSeparator)) + _catalog.games[game].name.shown();
        for (const std::string &text : wrapText(games, width, _canvas.measure(kNormal)))
        {
            if (y + line > kHeight - 26)
                break;
            _canvas.text(kPad, y, line, text, kNormal, Color::Ink);
            y += line;
        }
    }
}
