// The camera: the frame of the site and the stage, the shakes
GameFlowCamera = class GameFlowCamera
{
    TargetBox(index)
    {
        const c = this._castle;
        return { x: c.GetStageCenterX(index), front: c.GetStageFront(index), back: c.GetStageBack(index),
                 width: c.GetStageWidth(index), base: c.GetStageBase(index), height: c.GetStageHeight(index) };
    }

    // The stage plus the standing stages on the same line (towers at the ends of a wall); the middle stays the stage's
    FrameBox(index)
    {
        const c = this._castle;
        const box = this.TargetBox(index);
        let half = box.width*0.5;
        for (let k = index + 1; k < this._taken.length; k++)
        {
            if (this._taken[k] || Math.abs(c.GetStageFront(k) - box.front) > this.lineReach)
                continue;

            const reach = Math.max(Math.abs(c.GetStageCenterX(k) - c.GetStageWidth(k)*0.5 - box.x),
                                   Math.abs(c.GetStageCenterX(k) + c.GetStageWidth(k)*0.5 - box.x));
            half = Math.max(half, reach);
            box.height = Math.max(box.height, c.GetStageBase(k) + c.GetStageHeight(k) - box.base);
        }

        box.width = half*2;
        return box;
    }

    // Firing spot: whole stage in view, its middle within the lobbing reach, dry gentle ground; atOnce - place now
    FrameTarget(index, atOnce)
    {
        const c = this._castle;
        const box = this.FrameBox(index);
        const halfWidthTan = Math.tan(this.cameraFov*0.5*Math.PI/180)*this._hud.GetAspect();
        const x = box.x;
        const top = box.base + box.height;
        const half = (box.back - box.front)*0.5;

        // Farthest distance from the stage front at which its middle stays in reach from this ground height
        const reachFrom = (ground) =>
        {
            const up = Math.max(0, box.base + box.height*this.lobAim - ground - this.muzzleHeight);
            const range = this.lobRange*Math.sqrt(Math.max(0, 1 - 2*up/this.lobRange));
            const side = box.width*0.4;
            const middle = Math.min(this.fireReach, Math.sqrt(Math.max(0, range*range - side*side)));
            return Math.max(this.fireMin, middle - half);
        };

        // The ground under the battery changes the view height and the reach: two passes settle it
        let ground = 0;
        let y = 0;
        const byWidth = box.width*0.5*this.viewMargin/halfWidthTan;
        for (let i = 0; i < 2; i++)
        {
            const byHeight = (top - ground - this.cameraHeight)/Math.tan(this.topViewAngle*Math.PI/180);
            const view = Math.max(byWidth, byHeight) - this.cameraBack;
            const open = this._near >= 0 ? this._near : this.fireNear + this.fireWidth*box.width;
            const distance = Math.min(reachFrom(ground), Math.max(this.fireMin, open, view));
            y = box.front - distance;
            ground = c.GetGroundHeight(x, y);
        }

        // The ground between must stay clear of the muzzle-to-stage-foot line (a hill edge blocks flat shots)
        const open = (py, g) =>
        {
            const z0 = g + this.muzzleHeight, z1 = box.base + box.height*0.25;
            for (let k = 1; k < 12; k++)
            {
                const t = k/12;
                if (c.GetGroundHeight(x, py + (box.front - py)*t) > z0 + (z1 - z0)*t - this.sightMargin)
                    return false;
            }

            return true;
        };

        // Off water and steep slopes, within reach; under a stage on higher ground it may stand closer
        const bad = (py, steep, sight, closer) =>
        {
            const g = c.GetGroundHeight(x, py);
            const closest = (box.base - g > 60 ? this.fireMin*0.7 : this.fireMin)*closer;
            if (box.front - py > reachFrom(g) + 1 || box.front - py < closest - 1 || (sight && !open(py, g)))
                return true;

            for (let k = -1; k <= 1; k++)
            {
                if (c.GetGroundHeight(x, py + k*150) < this.waterGround)
                    return true;
            }

            return Math.abs(c.GetGroundHeight(x, py + 150) - g) > steep ||
                   Math.abs(c.GetGroundHeight(x, py - 150) - g) > steep ||
                   Math.abs(c.GetGroundHeight(x + 150, py) - g) > steep ||
                   Math.abs(c.GetGroundHeight(x - 150, py) - g) > steep;
        };

        // Nearest good place within the firing distances; the loop below relaxes the constraints one by one
        const near = (steep, sight, closer) =>
        {
            for (let i = 0; i < 40; i++)
            {
                const py = y + (i%2 == 1 ? -1 : 1)*Math.ceil(i/2)*100;
                if (!bad(py, steep, sight, closer))
                    return py;
            }

            return null;
        };

        let placed = null;
        for (const [steep, sight, closer] of [[1, true, 1], [1, true, 0.88], [2, true, 1], [1, false, 1],
                                              [2, false, 1]])
        {
            if (placed === null)
                placed = near(this.steepStand*steep, sight, closer);
        }

        if (placed === null)
        {
            placed = y;
            for (let i = 0; i < 30 && bad(placed, 1e9, false, 1); i++)
                placed -= 100;
        }

        y = placed;
        ground = c.GetGroundHeight(x, y);
        if (this._director)
            this._director.SetPivot(x, (box.front + box.back)*0.5, box.base + box.height*0.4);

        if (atOnce)
            this.PlacePlayer(x, y, ground);

        return { x: x, y: y, z: ground };
    }

    ClearStand(to)
    {
        if (typeof this._castle.ClearRubbleAround != "function")
            return;

        for (let k = 0; k <= 4; k++)
            this._castle.ClearRubbleAround(to.x, to.y - this.cameraBack*k/4, this.rubbleMargin + 60*k);
    }

    // Scripts cannot read 3D vectors back, so the position is also kept in _playerPos
    PlacePlayer(x, y, z)
    {
        const transform = this.player.Get().GetTransform();
        transform.SetPositionX(x);
        transform.SetPositionY(y);
        transform.SetPositionZ(z);
        this._playerPos = { x: x, y: y, z: z };
    }

    UpdateRumble(dt)
    {
        const rumble = this._castle.TakeRumble();
        this._rumbleTimer = Math.max(0, this._rumbleTimer - dt);
        if (!this._rig || this._rumbleTimer > 0 || rumble < this.rumbleShake)
            return;

        this._rumbleTimer = this.rumbleCooldown;
        this._rig.RewindAndPlay(rumble >= this.bigRumbleShake ? "explosion" : "shot");
    }
};
