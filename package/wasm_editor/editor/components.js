class GraphEdit {
    constructor(container, title, value, min, max, maxspread, onChange) {
        container.innerHTML = `
            <div class="editor_inspect_row">
                <label>${title}</label>
                <input type="number" style="width: 60px" step="0.01" min="${min}" max="${max}">
                <label style="flex: none">&plusmn;</label>
                <input type="number" style="width: 60px" step="0.01" min="0" max="${maxspread}">
                <button class="editor_top_button" title="Remove point">&#x29BB;</button>
            </div>
            <canvas class="editor_inspect_graph"></canvas>`;

        [this._valueInput, this._spreadInput] = container.querySelectorAll("input");
        this._canvas = container.querySelector("canvas");
        this._ctx = this._canvas.getContext("2d");
        this._absmin = min;
        this._absmax = max;
        this._maxspread = maxspread;
        this._onChange = onChange;
        this._selected = null;
        this._isdragging = false;
        let firstPoint = { x: -0.0001 };
        this._setPoint(firstPoint, value, 0.0);
        this._points = [firstPoint];

        this._valueInput.onchange = () => this._inputChanged();
        this._spreadInput.onchange = () => this._inputChanged();
        container.querySelector("button").onclick = () => this.pointRemove();

        this._canvas.onpointerdown = (e) => {
            let dist = 200;
            this._selected = null;
            for (const p of this._points) {
                const coords = this._coords(p.x, p.value);
                const dx = 2.0 * e.offsetX - coords.x;
                const dy = 2.0 * e.offsetY - coords.y;
                const ds = dx * dx + dy * dy;
                if (ds < dist) {
                    dist = ds;
                    this._selected = p;
                }
            }
            if (this._selected) {
                this._isdragging = true;
                this._canvas.setPointerCapture(e.pointerId);
            }
            this.draw();
            e.preventDefault();
        };
        this._canvas.onpointermove = (e) => {
            if (this._selected && this._isdragging) {
                const [fx, fy, fw, fh] = this._field();
                if (this._selected.x >= 0.0) {
                    this._selected.x = Math.max(0.0, Math.min((2.0 * e.offsetX - fx) / fw, 1.0));
                }
                this._setPoint(this._selected, (1.0 - (2.0 * e.offsetY - fy) / fh) * (this._vmax - this._vmin) + this._vmin, this._selected.spread);
                this.draw();
            }
        };
        this._canvas.onpointerup = (e) => {
            if (this._selected && this._isdragging) {
                this._onChange(this.getValue());
            }
            this._isdragging = false;
        };
        this._canvas.ondblclick = (e) => {
            const [fx, fy, fw, fh] = this._field();
            const x = (2.0 * e.offsetX - fx) / fw;
            const y = (1.0 - (2.0 * e.offsetY - fy) / fh) * (this._vmax - this._vmin) + this._vmin;

            if (x >= 0.0 && x <= 1.0 && y >= this._vmin && y <= this._vmax) {
                let point = { x: x };
                this._setPoint(point, y, 0.0);
                this._points.push(point);
                this._selected = point;
                this.draw();
                this._onChange(this.getValue());
            }
        };
        this.draw();
    }
    _setPoint(p, value, spread) {
        p.value = Math.max(this._absmin, Math.min(this._absmax, value));
        p.spread = Math.max(0.0, Math.min(this._maxspread, spread));
        p.lower = Math.max(p.value - p.spread, this._absmin);
        p.upper = Math.min(p.value + p.spread, this._absmax);
    }
    _inputChanged() {
        this._setPoint(this._selected || this._points[0], parseFloat(this._valueInput.value) || 0.0, parseFloat(this._spreadInput.value) || 0.0);
        this._onChange(this.getValue());
        this.draw();
    }
    _field() {
        const w = this._canvas.width, h = this._canvas.height;
        return [0.08 * w, 0.1 * h, 0.88 * w, 0.8 * h]; // xstart, ystart, width, height
    }
    _coords(x, y) {
        const [fx, fy, fw, fh] = this._field();
        return {
            x: x * fw + fx, y: (1.0 - (y - this._vmin) / (this._vmax - this._vmin)) * fh + fy
        };
    }
    draw() {
        const current = this._selected || this._points[0];
        this._valueInput.value = Number(current.value.toFixed(2));
        this._spreadInput.value = Number(current.spread.toFixed(2));

        let vmin = 0.0, vmax = 0.0;
        for (const p of this._points) {
            vmax = Math.max(vmax, p.upper);
            vmin = Math.min(vmin, p.lower);
        }
        if (vmax - vmin < 0.0001) {
            vmax = vmin + 0.0001;
        }
        this._vmin = vmin;
        this._vmax = vmax;

        const canvas = this._canvas;
        if (canvas.clientWidth == 0) {
            return;
        }
        canvas.width = 2.0 * canvas.clientWidth;
        canvas.height = 2.0 * canvas.clientHeight;

        const ctx = this._ctx;
        const w = canvas.width, h = canvas.height;
        const [fx, fy, fw, fh] = this._field();
        const points = this.getValue();
        const zerooff = 1.0 - (0.0 - this._vmin) / (this._vmax - this._vmin);

        ctx.lineWidth = 1;
        ctx.font = "10px arial";
        ctx.strokeStyle = "#888888";
        ctx.beginPath();
        ctx.moveTo(fx, fy);
        ctx.lineTo(fx, fy + fh);
        ctx.moveTo(fx, fy + fh * zerooff);
        ctx.lineTo(fx + fw, fy + fh * zerooff);
        ctx.stroke();
        ctx.textAlign = "right";
        ctx.fillStyle = "#000000";
        ctx.fillText(Number(this._vmax.toFixed(2)).toString(), fx - 0.01 * w, fy + 4);
        ctx.fillText(Number(this._vmin.toFixed(2)).toString(), fx - 0.01 * w, fy + fh + 4);

        let value = this._coords(0.0, points[0].value);
        let lower = this._coords(0.0, points[0].lower);
        let upper = this._coords(0.0, points[0].upper);
        const lastp = points[points.length - 1];
        points.push({ x: 1.0, value: lastp.value, lower: lastp.lower, upper: lastp.upper });

        for (let i = 0; i < points.length - 1; i++) {
            const arcposx = value.x, arcposy = value.y;
            ctx.beginPath();
            ctx.strokeStyle = "#888888";
            ctx.moveTo(lower.x, lower.y);
            lower = this._coords(points[i + 1].x, points[i + 1].lower);
            ctx.lineTo(lower.x, lower.y);
            ctx.moveTo(upper.x, upper.y);
            upper = this._coords(points[i + 1].x, points[i + 1].upper);
            ctx.lineTo(upper.x, upper.y);
            ctx.stroke();
            ctx.beginPath();
            ctx.strokeStyle = "#000000";
            ctx.moveTo(value.x, value.y);
            value = this._coords(points[i + 1].x, points[i + 1].value);
            ctx.lineTo(value.x, value.y);
            ctx.stroke();
            ctx.beginPath();
            ctx.arc(arcposx, arcposy, 3, 0, 2 * Math.PI);
            ctx.fillStyle = (points[i] == current ?"#ff3333" : "#d0d0d0");
            ctx.fill();
            ctx.stroke();
        }
    }
    pointRemove() {
        if (this._selected && this._selected.x >= 0.0) {
            this._points = this._points.filter(p => p != this._selected);
        }
        this._selected = null;
        this.draw();
        this._onChange(this.getValue());
    }
    setValue(v) {
        this._selected = null;
        if (v.length) {
            const sorted = v.sort((a, b) => a.x - b.x);
            this._points = [];
            for (const p of sorted) {
                const isFirst = this._points.length == 0;
                let point = { x: isFirst ? -0.0001 : p.x };
                this._setPoint(point, p.value, p.spread);
                this._points.push(point);
            }
        }
        this.draw();
    }
    getValue() {
        return [...this._points].sort((a, b) => a.x - b.x);
    }
}

class ColorGraphEdit {
    static hsv2rgb(h, s, v) {
        const f = (n) => {
            const k = (n + h * 6.0) % 6.0;
            return Math.round(255.0 * (v - v * s * Math.max(0.0, Math.min(k, 4.0 - k, 1.0))));
        };
        return (f(5) << 16) | (f(3) << 8) | f(1);
    }
    static rgb2hsv(c) {
        const r = ((c >> 16) & 255) / 255.0, g = ((c >> 8) & 255) / 255.0, b = (c & 255) / 255.0;
        const v = Math.max(r, g, b), d = v - Math.min(r, g, b);
        const h = d == 0.0 ? 0.0 : v == r ? ((g - b) / d + 6.0) % 6.0 : v == g ? (b - r) / d + 2.0 : (r - g) / d + 4.0;
        return { h: h / 6.0, s: v == 0.0 ? 0.0 : d / v, v: v };
    }
    static css(c) {
        return "#" + c.toString(16).padStart(6, "0");
    }
    constructor(container, title, onChange) {
        container.innerHTML = `
            <div class="editor_inspect_row">
                <label>${title}</label>
            </div>
            <div class="editor_inspect_row">
                <canvas class="editor_inspect_graph" style="flex: 1; width: auto"></canvas>
                <canvas class="editor_inspect_graph" style="width: 20px"></canvas>
            </div>
            <div class="editor_inspect_row">
                <canvas class="editor_inspect_graph" style="flex: 1; width: auto; height: 16px"></canvas>
                <button class="editor_top_button" title="Remove point">&#x29BB;</button>
            </div>`;

        [this._svCanvas, this._hCanvas, this._stripCanvas] = container.querySelectorAll("canvas");
        this._onChange = onChange;
        this._margin = 3;
        this.setValue([]);

        container.querySelector("button").onclick = () => this.pointRemove();
        this._drag(this._svCanvas, 0, (x, y) => {
            this._selected.s = x;
            this._selected.v = 1.0 - y;
        });
        this._drag(this._hCanvas, 0, (x, y) => {
            this._selected.h = y;
        });
        this._drag(this._stripCanvas, this._margin, (x, y, isDown) => {
            if (isDown) {
                const fw = this._stripCanvas.clientWidth - 2 * this._margin;
                this._selected = this._points.find(p => Math.abs(p.x - x) * fw < 4);
                if (this._selected == null) {
                    this._selected = { x: x, ...ColorGraphEdit.rgb2hsv(this._colorAt(x)) };
                    this._points.push(this._selected);
                }
            }
            else if (this._selected != this._points[0]) {
                this._selected.x = x;
            }
        });
    }
    _drag(canvas, margin, fn) {
        const pos = (e) => [
            Math.max(0.0, Math.min((e.offsetX - margin) / (canvas.clientWidth - 2 * margin), 1.0)),
            Math.max(0.0, Math.min(e.offsetY / canvas.clientHeight, 1.0))
        ];
        canvas.onpointerdown = (e) => {
            canvas.setPointerCapture(e.pointerId);
            fn(...pos(e), true);
            this.draw();
            e.preventDefault();
        };
        canvas.onpointermove = (e) => {
            if (canvas.hasPointerCapture(e.pointerId)) {
                fn(...pos(e), false);
                this.draw();
            }
        };
        canvas.onpointerup = () => this._onChange(this.getValue());
    }
    _colorAt(x) {
        const points = this.getValue();
        const i = points.findLastIndex(p => p.x <= x);
        const l = points[i], r = points[i + 1] || l;
        const t = r.x > l.x ? (x - l.x) / (r.x - l.x) : 0.0;
        const mix = (shift) => Math.round(((l.color >> shift) & 255) * (1.0 - t) + ((r.color >> shift) & 255) * t) << shift;
        return mix(16) | mix(8) | mix(0);
    }
    _resize(canvas) {
        canvas.width = 2.0 * canvas.clientWidth;
        canvas.height = 2.0 * canvas.clientHeight;
        return [canvas.getContext("2d"), canvas.width, canvas.height];
    }
    draw() {
        if (this._svCanvas.clientWidth == 0) {
            return;
        }
        const current = this._selected;
        let [ctx, w, h] = this._resize(this._svCanvas);
        ctx.fillStyle = ColorGraphEdit.css(ColorGraphEdit.hsv2rgb(current.h, 1.0, 1.0));
        ctx.fillRect(0, 0, w, h);
        for (const [x1, y1, from, to] of [[w, 0, "rgba(255,255,255,1)", "rgba(255,255,255,0)"], [0, h, "rgba(0,0,0,0)", "rgba(0,0,0,1)"]]) {
            const gradient = ctx.createLinearGradient(0, 0, x1, y1);
            gradient.addColorStop(0, from);
            gradient.addColorStop(1, to);
            ctx.fillStyle = gradient;
            ctx.fillRect(0, 0, w, h);
        }
        ctx.lineWidth = 2;
        ctx.strokeStyle = current.v > 0.5 ? "#000000" : "#ffffff";
        ctx.beginPath();
        ctx.arc(current.s * w, (1.0 - current.v) * h, 6, 0, 2 * Math.PI);
        ctx.stroke();

        [ctx, w, h] = this._resize(this._hCanvas);
        const hues = ctx.createLinearGradient(0, 0, 0, h);
        for (let i = 0; i <= 6; i++) {
            hues.addColorStop(i / 6.0, ColorGraphEdit.css(ColorGraphEdit.hsv2rgb(i / 6.0, 1.0, 1.0)));
        }
        ctx.fillStyle = hues;
        ctx.fillRect(0, 0, w, h);
        ctx.fillStyle = "#000000";
        ctx.fillRect(0, current.h * h - 2, w, 4);

        [ctx, w, h] = this._resize(this._stripCanvas);
        const m = 2 * this._margin, fw = w - 2 * m;
        const points = this.getValue();
        const strip = ctx.createLinearGradient(m, 0, m + fw, 0);
        for (const p of points) {
            strip.addColorStop(p.x, ColorGraphEdit.css(p.color));
        }
        ctx.fillStyle = strip;
        ctx.fillRect(0, 0, w, h);
        ctx.lineWidth = 2;
        ctx.strokeStyle = "#000000";
        for (const p of this._points) {
            ctx.fillStyle = p == current ? "#000000" : "#ffffff";
            ctx.fillRect(m + p.x * fw - 3, 0, 6, h);
            ctx.strokeRect(m + p.x * fw - 3, 0, 6, h);
        }
    }
    pointRemove() {
        this._points = this._points.filter(p => p == this._points[0] || p != this._selected);
        this._selected = this._points[0];
        this.draw();
        this._onChange(this.getValue());
    }
    setValue(v) {
        const sorted = v.length ? [...v].sort((a, b) => a.x - b.x) : [{ x: 0.0, color: 0xffffff }];
        this._points = sorted.map((p, i) => ({ x: i == 0 ? 0.0 : p.x, ...ColorGraphEdit.rgb2hsv(p.color) }));
        this._selected = this._points[0];
        this.draw();
    }
    getValue() {
        return [...this._points].sort((a, b) => a.x - b.x).map(p => ({ x: p.x, color: ColorGraphEdit.hsv2rgb(p.h, p.s, p.v) }));
    }
}
