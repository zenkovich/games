// The pause and the settings, the texts of the language
GameHudPause = class GameHudPause
{
    // inBattle - else the menu settings; captions - { quality, language } and { sound, music, haptics } on/off
    ShowPause(visible, inBattle, captions)
    {
        this.Init();
        const w = this._w;
        if (visible)
        {
            this._pauseInBattle = inBattle;
            this.TranslatePause();
            w.pausePlate.SetEnabled(inBattle && !!this._levelText);
            this.FitText(w.pausePlateText, this._levelText || "", 24, 16, 200, 1, true);
            w.resume.SetEnabled(inBattle);
            w.restart.SetEnabled(inBattle);
            w.map.SetEnabled(inBattle);
            w.language.SetEnabled(!inBattle);
            this.SetSettingsCaptions(captions);

            // Enabled buttons from the top (c_pause: 344 x 102 every 152 units), the toggles in one row under them
            const rows = [w.resume, w.restart, w.map, w.quality, w.language].filter((b) => b.IsEnabled());
            // The menu settings have no level plate: a shorter window, buttons closer to the ribbon
            const first = inBattle ? 151 : 131;
            const left = (588 - this.pauseButtonWidth)*0.5;
            for (let i = 0; i < rows.length; i++)
            {
                rows[i].GetLayout().SetOffsetMin(new Vec2(left, -(first + i*152.3) - 102));
                rows[i].GetLayout().SetOffsetMax(new Vec2(left + this.pauseButtonWidth, -(first + i*152.3)));
            }

            const toggles = [w.sound, w.music, w.haptics];
            const toggleTop = first + rows.length*152.3;
            for (let i = 0; i < toggles.length; i++)
            {
                const x = 294 + (i - 1)*124;
                toggles[i].GetLayout().SetOffsetMin(new Vec2(x - 50, -toggleTop - 102));
                toggles[i].GetLayout().SetOffsetMax(new Vec2(x + 50, -toggleTop));
            }

            const height = first + rows.length*152.3 + 102 + (inBattle && this._levelText ? 143 : 82);
            const top = 680.5 - height*0.5;
            this.PlaceMid(w.pauseWindow, 67, top, 588, height);

            // The interface keeps real time in the pause
            delete this._closing.pause;
            this.Cancel(w.pause);
            this._open.pause = true;
            w.pause.SetEnabled(true);
            this.Replay(w.pause, "show");
        }
        else if (this._open.pause)
        {
            this._open.pause = false;
            this._closing.pause = true;
            w.pause.SetState("show", false);
            this.HideLater(w.pause, 0.24, () => { delete this._closing.pause; }, true);
        }

        this.UpdateAreas();
    }

    // Static labels and captions of the screens and list templates; the rest is translated as shown
    Translate()
    {
        this.Init();
        const T = GameFlow.T;
        const labels = { "battle/actions/release/caption": "Отпустить", "battle/actions/detonate/caption": "Взорвать",
                         "battle/actions/finish/caption": "Готово", "battle/stage banner/sub": "этап пройден!",
                         "result/window/panel/offer/label": "Предложение:",
                         "result/window/offers/title/text": "Совет арсенала",
                         "templates/row/buy/max": "МАКС", "templates/offer/buy/max": "МАКС",
                         "templates/card/badge/caption": "Уровень" };
        this._badgeCaption = undefined;
        for (const path of Object.keys(labels))
        {
            const label = this.Find(this._actor, path);
            if (label)
                label.SetText(T(labels[path]));
        }

        const retryWide = this.Find(this._actor, "result/window/buttons/retry wide");
        if (retryWide)
            retryWide.SetCaption(T("Заново"));

        if (this._open.pause)
            this.TranslatePause();

        this._w.menuPlay.SetCaption(T("В бой!"));

        for (const [name, text] of [["bank", "Банк"], ["campaign", "Бой"], ["arsenal", "Арсенал"]])
        {
            const tab = this.Find(this._actor, "menu/bottom/tabs/" + name);
            for (const part of ["caption", "caption on"])
            {
                const caption = tab ? tab.GetLayer(part) : null;
                if (caption && caption.drawable)
                    caption.drawable.text = T(text);
            }
        }
    }

    // The title's children "dot left" and "dot right" stand beside the text as drawn
    PlaceTitleDots(label, title, maxHeight, minHeight, width)
    {
        const left = this.Find(label, "dot left"), right = this.Find(label, "dot right");
        if (!left || !right)
            return;

        const half = this.DrawnWidth(title, this.FitHeight(title, maxHeight, minHeight, width, 1, true), true)*0.5 + 16;
        left.GetLayout().SetOffsetMin(new Vec2(-half - 14, -7));
        left.GetLayout().SetOffsetMax(new Vec2(-half, 7));
        right.GetLayout().SetOffsetMin(new Vec2(half, -7));
        right.GetLayout().SetOffsetMax(new Vec2(half + 14, 7));
    }

    TranslatePause()
    {
        const w = this._w;
        const T = GameFlow.T;
        const inBattle = !!this._pauseInBattle;
        const title = T(inBattle ? "Пауза" : "Настройки");
        this.FitText(w.pauseTitle, title, 42, 24, 400, 1, true);
        this.PlaceTitleDots(w.pauseTitle, title, 42, 24, 400);
        this.FitCaption(w.resume, T("Продолжить"));
        this.FitCaption(w.restart, T("Заново"));
        this.FitCaption(w.map, T("К замкам"));
    }

    SetWeaponNames(names)
    {
        this._names = names;
        if (this._selected >= 0 && this._w.weaponNameText)
            this.FitText(this._w.weaponNameText, names[this._selected] || "", 28, 16, 236, 1, true);
    }

    SetSettingsCaptions(captions)
    {
        const w = this._w;
        this.FitCaption(w.quality, captions.quality || "");
        this.FitCaption(w.language, captions.language || "");
        for (const name of ["sound", "music", "haptics"])
        {
            const on = captions[name] !== false;
            this.ShowLayer(w[name], "icon", on);
            this.ShowLayer(w[name], "icon off", !on);
        }
    }

    // Caption and icon stand together in the middle between the side flourishes; a long caption shrinks
    FitCaption(button, text)
    {
        const caption = this.Find(button, "caption");
        const icon = this.Find(button, "icon");
        if (!caption || !icon)
        {
            button.SetCaption(text);
            return;
        }

        const gap = 12;
        const shift = this.pauseIconShift[String(button.GetName())] || 0;
        const room = this.pauseButtonWidth - this.pauseSide*2 - this.pauseIcon - shift - gap;
        const height = this.FitHeight(text, 30, 16, room, 1, true);
        caption.SetHeight(height);
        caption.SetText(text);
        // The engine's own measure: the advance table is a little off at some sizes
        const measured = this._factory ? this._factory.MeasureText(caption, text, height) : 0;
        const width = Math.min(room, measured > 0 ? measured : this.DrawnWidth(text, height, true));
        const left = (this.pauseButtonWidth - (this.pauseIcon + shift + gap + width))*0.5;
        icon.GetLayout().SetOffsetMin(new Vec2(left + shift, -25));
        icon.GetLayout().SetOffsetMax(new Vec2(left + shift + this.pauseIcon, 33));

        const middle = left + this.pauseIcon + shift + gap + width*0.5;
        caption.GetLayout().SetOffsetMin(new Vec2(middle - width*0.5 - 14, 8));
        caption.GetLayout().SetOffsetMax(new Vec2(middle + width*0.5 + 14, 0));
    }
};
