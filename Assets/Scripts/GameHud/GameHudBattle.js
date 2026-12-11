// The battle HUD: the level, the stage track, the progress, the actions, the hints, the banners
GameHudBattle = class GameHudBattle
{
    ShowBattle(visible)
    {
        this.Init();
        this._w.battle.SetEnabled(visible);
        this.UpdateAreas();
    }

    // "Уровень 5 · Name": the level on the plate's top line, the name under it
    SetLevel(title)
    {
        this.Init();
        this._stageTrack = "";
        const w = this._w;
        const parts = String(title).split(" · ");
        const single = parts.length < 2;
        w.levelTitle.SetEnabled(!single);
        w.levelTitle.SetText(parts[0]);
        const name = single ? parts[0] : parts.slice(1).join(" · ");
        this.FitText(w.levelName, name, 34, 17, 236);
        w.levelName.GetLayout().SetAnchorMax(new Vec2(1, single ? 1 : 0.5));
        w.levelName.GetLayout().SetOffsetMax(new Vec2(-16, single ? -8 : 6));
        this._levelText = parts[0];
    }

    // stages - [{ name, kind, taken }] in falling order, current - stage in play, share - 0..1 of it to its goal
    SetStages(stages, current, share)
    {
        this.Init();
        this._stagesUsed = true;
        this.ShowStages(stages, current, share);
    }

    // The marks over the buildings are gone; the stage track replaces them
    SetTargets(marks)
    {
    }

    ShowStages(stages, current, share)
    {
        const w = this._w;
        const count = Math.min(stages.length, this._stageItems.length);
        w.stages.SetEnabled(count > 0);
        if (count == 0)
        {
            this._stagesKey = "";
            this._stageTaken = [];
            return;
        }

        const width = w.stages.GetTransform().GetWidth();
        let key = current + "#" + width;
        for (let i = 0; i < count; i++)
            key += "|" + stages[i].name + ":" + stages[i].kind + ":" + (stages[i].taken ? 1 : 0);

        if (key != this._stagesKey)
        {
            const track = stages.slice(0, count).map((st) => st.name + ":" + st.kind).join("|");
            const sameTrack = track == this._stageTrack;
            this._stageTrack = track;
            this._stagesKey = key;
            this.LayoutStages(stages, count, current, width);

            for (let i = 0; i < count; i++)
            {
                const taken = !!stages[i].taken;
                if (sameTrack && taken && !this._stageTaken[i])
                {
                    this.Replay(this._stageItems[i].widget, "taken");
                    this.ShowStageTaken(stages[i].name, stages[i].kind);
                }
            }

            this._stageTaken = stages.slice(0, count).map((s) => !!s.taken);
            for (let i = 0; i < count; i++)
                this._stageItems[i].fill = -1;
        }

        for (let i = 0; i < count; i++)
        {
            const item = this._stageItems[i];
            const taken = !!stages[i].taken;
            const fill = taken ? 1 : Math.max(0, Math.min(1, i == current ? share : stages[i].share || 0));
            if (Math.abs(fill - item.fill) <= 0.004)
                continue;

            item.fill = fill;
            item.ring.SetEnabled(taken || i == current || fill > 0.004);
            item.ring.GetImage().SetFill(fill);
        }
    }

    // The ring fills up to the stage's goal (full when taken); the disc of the one in play is bigger
    PlaceStageRing(item, now, taken)
    {
        const radius = now ? this.stageRingNow : this.stageRing;
        for (const ring of [item.ringBack, item.ring])
        {
            const layout = ring.GetLayout();
            layout.SetOffsetMin(new Vec2(-radius, -radius));
            layout.SetOffsetMax(new Vec2(radius, radius));
        }

        item.ringBack.SetEnabled(true);
        item.ring.SetEnabled(now || taken || item.fill > 0.004);
    }

    LayoutStages(stages, count, current, width)
    {
        const step = Math.min(this.stageStep, width/count);
        const scale = Math.min(this.stageScale, (step - 6)/this.stageSize);
        const lift = this.stageLift;
        const start = (width - step*count)*0.5;
        const labels = count <= 5;
        for (let i = 0; i < this._stageItems.length; i++)
        {
            const item = this._stageItems[i];
            const shown = i < count;
            item.widget.SetEnabled(shown);
            if (!shown)
                continue;

            const stage = stages[i];
            const center = start + step*(i + 0.5);
            const layout = item.widget.GetLayout();
            layout.SetOffsetMin(new Vec2(center - this.stageSize*0.5, -125 + lift));
            layout.SetOffsetMax(new Vec2(center + this.stageSize*0.5, lift));
            if (item.scale != scale)
            {
                item.scale = scale;
                item.widget.GetTransform().SetScale2D(new Vec2(scale, scale));
            }

            const icon = this.StageIcon(stage);
            if (icon != item.iconName)
            {
                item.iconName = icon;
                item.icon.SetImageName(icon);
            }

            const taken = !!stage.taken;
            const now = i == current && !taken;
            item.check.SetEnabled(taken);
            item.widget.SetStateForcible("taken", taken);
            this.PlaceStageRing(item, now, taken);
            item.glow.SetEnabled(false);
            item.now.SetEnabled(now);
            item.widget.SetState("now", now);
            item.icon.SetTransparency(taken || now ? 1 : 0.72);
            item.medallion.SetTransparency(taken || now ? 1 : 0.8);

            const text = labels || now ? String(stage.name || "") : "";
            if (text != item.text)
            {
                item.text = text;
                item.name.SetText(text);
            }
        }

        for (let i = 0; i < this._stageArrows.length; i++)
        {
            const arrow = this._stageArrows[i];
            const shown = i < count - 1 && step - 114*scale >= 24;
            arrow.SetEnabled(shown);
            if (!shown)
                continue;

            const x = start + step*(i + 1);
            arrow.GetLayout().SetOffsetMin(new Vec2(x - 8, -75 + lift));
            arrow.GetLayout().SetOffsetMax(new Vec2(x + 8, -51 + lift));
        }
    }

    StageIcon(stage)
    {
        const kinds = { wall: "wall", walls: "wall", defense: "tower", defence: "tower", tower: "tower",
                        towers: "tower", buildings: "house", building: "house", house: "house", houses: "house",
                        keep: "keep", donjon: "keep", main: "keep", citadel: "keep", gate: "gate", gates: "gate",
                        palisade: "palisade", fence: "palisade" };
        let kind = kinds[String(stage.kind || "").toLowerCase()];
        if (!kind)
        {
            const name = String(stage.name || "").toLowerCase();
            const words = [["стен", "wall"], ["башн", "tower"], ["укреп", "tower"], ["ворот", "gate"],
                           ["частокол", "palisade"], ["донжон", "keep"], ["цитадел", "keep"], ["замок", "keep"]];
            const found = words.find((wd) => name.indexOf(wd[0]) >= 0);
            kind = found ? found[1] : "house";
        }

        return "UI/Kit/st_" + kind + ".png";
    }

    ShowStageTaken(name, kind)
    {
        this.Init();
        const w = this._w;
        this.FitText(w.stageBannerTitle, name || GameFlow.T("Этап"), 40, 24, 480, 1, true);
        w.stageBannerIcon.SetImageName(this.StageIcon({ name: name, kind: kind }));
        w.stageBanner.SetEnabled(true);
        this.Replay(w.stageBanner, "show");
        this.HideLater(w.stageBanner, 2.25);
        w.banner.SetEnabled(false);
    }

    // share - destroyed part 0..1, thresholds - shares for 1, 2, 3 stars (above 1 - none on the bar)
    SetProgress(share, thresholds)
    {
        this.Init();

        const w = this._w;
        const width = w.bar.GetTransform().GetWidth() - 16;
        const percent = Math.floor(share*100 + 0.001);
        const key = thresholds.join(",") + "@" + width;
        if (percent == this._percent && key == this._thresholds)
            return;

        const marks = this._barMarks;
        if (key != this._thresholds)
        {
            this._thresholds = key;
            for (let i = 0; i < marks.length; i++)
            {
                const shown = i < thresholds.length && thresholds[i] <= 1;
                marks[i].SetEnabled(shown);
                if (shown)
                {
                    const x = 7 + width*thresholds[i];
                    marks[i].GetLayout().SetOffsetMin(new Vec2(x - 30, -30));
                    marks[i].GetLayout().SetOffsetMax(new Vec2(x + 30, 30));
                }
            }
        }

        const before = this._percent;
        this._percent = percent;
        w.percent.SetText(percent + "%");
        w.barFill.SetEnabled(share > 0.02);
        w.barFill.GetLayout().SetOffsetMax(new Vec2(8 + Math.max(24, width*Math.min(1, share)), -8));

        for (let i = 0; i < marks.length && i < thresholds.length; i++)
        {
            const lit = share >= thresholds[i];
            const layer = marks[i].GetLayer("on");
            if (layer.IsEnabled() != lit)
            {
                layer.SetEnabled(lit);
                if (lit && before >= 0)
                    this.Replay(marks[i], "pop");
            }
        }
    }

    SetAction(name, visible)
    {
        this.Init();
        const widget = this._w[name];
        if (!widget || widget.IsEnabled() == visible)
            return;

        widget.SetEnabled(visible);
        if (visible)
            this.Replay(widget, "pop");
    }

    // An empty text hides the hint
    SetHint(text)
    {
        this.Init();
        if (text == this._hint)
            return;

        this._hint = text;
        const hint = this._w.hint;
        if (text == "")
        {
            hint.SetEnabled(false);
            return;
        }

        this._w.hintText.SetText(text);
        hint.SetEnabled(true);
        this.Replay(hint, "pop");
    }

    GetHint()
    {
        return this._hint;
    }

    // "Title · more" puts the rest under the ribbon
    ShowBanner(title)
    {
        this.Init();
        const w = this._w;
        const parts = String(title).split(" · ");
        this.FitText(w.bannerTitle, parts[0], 40, 24, 520, 1, true);
        w.bannerSub.SetEnabled(parts.length > 1);
        w.bannerSub.SetText(parts.slice(1).join(" · "));
        w.banner.SetEnabled(true);
        this.Replay(w.banner, "show");
        this.HideLater(w.banner, 2.0);
    }

    ShowToast(text)
    {
        this.Init();
        this._w.toast.SetText(text);
        this._w.toast.SetEnabled(true);
        this.Replay(this._w.toast, "show");
        this.HideLater(this._w.toast, 1.6);
    }

    // The HUD fades away while the bars and vignette come in; caption above
    SetCinema(on, caption)
    {
        this.Init();
        if (on)
            this._w.cinemaCaption.SetText(caption || "");

        this._w.cinema.SetState("on", on);
        this._w.battle.SetState("away", on);
    }
};
