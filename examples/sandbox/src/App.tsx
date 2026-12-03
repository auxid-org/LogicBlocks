// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

import { Component, createRef, Fragment, type ChangeEvent } from 'react'
import { LogicBlocks, type GraphInfo } from './LogicBlocks';
import './App.css'

const LOAD_ERRORS = [
  'TooSmall',
  'BadMagic',
  'UnsupportedVersion',
  'SizeMismatch',
  'BadDirectory',
  'BadHash',
  'BadStrings',
  'BadTypes',
  'BadGraphs',
  'BadFunctions',
];

const LBG_ERRORS = [
  'TooSmall',
  'BadMagic',
  'UnsupportedVersion',
  'BadDirectory',
  'BadHash',
  'MissingChunk',
  'BadChunk',
  'BadContent',
  'DuplicateName',
];

interface AppState {
  graphs: GraphInfo[];
  activeGraph: number;
  breadcrumb: number[];
  canBack: boolean;
  canForward: boolean;
  usages: string[];
  fileError: string | null;
}

class App extends Component<Record<string, never>, AppState> {
  private readonly lb = new LogicBlocks();
  private readonly canvasRef = createRef<HTMLCanvasElement>();
  private readonly fileInputRef = createRef<HTMLInputElement>();
  private pollTimer: number | null = null;
  private lastUiVersion = -1;
  private mounted = false;

  state: AppState = {
    graphs: [],
    activeGraph: 0xFFFFFFFF,
    breadcrumb: [],
    canBack: false,
    canForward: false,
    usages: [],
    fileError: null,
  };

  componentDidMount(): void {
    this.mounted = true;
    const canvas = this.canvasRef.current;
    if (!canvas) return;

    // LogicBlocks logs the failure itself; catching here keeps it from becoming an unhandled rejection.
    this.lb.initialize(canvas).then(() => {
      if (this.mounted) this.refreshPanel(true);
    }).catch(() => {});

    this.pollTimer = window.setInterval(() => {
      this.refreshPanel(false);
    }, 200);
  }

  componentWillUnmount(): void {
    this.mounted = false;
    if (this.pollTimer !== null) {
      window.clearInterval(this.pollTimer);
      this.pollTimer = null;
    }
    this.lb.dispose();
  }

  private refreshPanel(force: boolean): void {
    if (!this.mounted) return;
    const version = this.lb.uiVersion();
    if (!force && version === this.lastUiVersion) return;
    this.lastUiVersion = version;
    this.setState({
      graphs: this.lb.graphs(),
      activeGraph: this.lb.activeGraph(),
      breadcrumb: this.lb.breadcrumb(),
      canBack: this.lb.canBack(),
      canForward: this.lb.canForward(),
      usages: this.lb.usages(),
    });
  }

  private readonly handleBack = (): void => {
    this.lb.back();
    this.refreshPanel(true);
  };

  private readonly handleForward = (): void => {
    this.lb.forward();
    this.refreshPanel(true);
  };

  private readonly handleOpenGraph = (id: number): void => {
    this.lb.openGraph(id);
    this.refreshPanel(true);
  };

  private readonly handleOpenUsage = (index: number): void => {
    this.lb.openUsage(index);
    this.refreshPanel(true);
  };

  private readonly handleCloseUsages = (): void => {
    this.setState({ usages: [] });
  };

  private readonly handleSave = (): void => {
    const bytes = this.lb.saveProject();
    if (bytes.byteLength === 0) return;
    const copy = new Uint8Array(bytes.byteLength);
    copy.set(bytes);
    const blob = new Blob([copy], { type: 'application/octet-stream' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'project.lbp';
    a.click();
    URL.revokeObjectURL(url);
    this.setState({ fileError: null });
    this.refreshPanel(true);
  };

  private readonly handleOpenClick = (): void => {
    this.fileInputRef.current?.click();
  };

  private readonly handleFileChange = async (e: ChangeEvent<HTMLInputElement>): Promise<void> => {
    const file = e.target.files?.[0];
    e.target.value = '';
    if (!file) return;

    const bytes = new Uint8Array(await file.arrayBuffer());
    if (!this.mounted) return;

    if (file.name.toLowerCase().endsWith('.lbg')) {
      const graphName = file.name.slice(0, -4) || 'Imported';
      const code = this.lb.importLbg(bytes, graphName);
      if (code !== 0) {
        const reason = LBG_ERRORS[code - 1] ?? `Error ${code}`;
        this.setState({ fileError: `Import failed: ${reason}` });
      } else {
        this.setState({ fileError: null });
      }
    } else {
      const code = this.lb.loadProject(bytes);
      if (code !== 0) {
        const reason = LOAD_ERRORS[code - 1] ?? `Error ${code}`;
        this.setState({ fileError: `Load failed: ${reason}` });
      } else {
        this.setState({ fileError: null });
      }
    }
    this.refreshPanel(true);
  };

  render() {
    const { graphs, activeGraph, breadcrumb, canBack, canForward, usages, fileError } = this.state;

    return (
      <div className="lb-shell">
        {/* No id: LogicBlocks assigns a unique one and passes that selector to the renderer. */}
        <canvas ref={this.canvasRef} className="lb-canvas"></canvas>

        <aside className="lb-panel" aria-label="Graph navigation">
          <div className="lb-file-row">
            <button type="button" className="lb-file-btn" onClick={this.handleSave}>
              Save
            </button>
            <button type="button" className="lb-file-btn" onClick={this.handleOpenClick}>
              Open
            </button>
            <input
              ref={this.fileInputRef}
              type="file"
              accept=".lbp,.lbg"
              style={{ display: 'none' }}
              onChange={this.handleFileChange}
            />
          </div>
          {fileError && <div className="lb-file-error">{fileError}</div>}

          <div className="lb-nav-row">
            <button type="button" className="lb-nav-btn" disabled={!canBack} onClick={this.handleBack} title="Back (Alt+Left)">
              ←
            </button>
            <button type="button" className="lb-nav-btn" disabled={!canForward} onClick={this.handleForward} title="Forward (Alt+Right)">
              →
            </button>
            <div className="lb-breadcrumb">
              {breadcrumb.map((gid, idx) => {
                const name = graphs[gid]?.name ?? `#${gid}`;
                return (
                  <Fragment key={`${gid}-${idx}`}>
                    {idx > 0 && <span className="lb-crumb-sep"> / </span>}
                    <button type="button" className="lb-crumb-btn" onClick={() => this.handleOpenGraph(gid)}>
                      {name}
                    </button>
                  </Fragment>
                );
              })}
            </div>
          </div>

          <div className="lb-section">
            <div className="lb-section-header">
              <span className="lb-section-title">Graphs</span>
            </div>
            <div className="lb-list">
              {graphs.map((g) => (
                <button
                  key={g.id}
                  type="button"
                  className={g.id === activeGraph ? 'lb-item lb-item-active' : 'lb-item'}
                  onClick={() => this.handleOpenGraph(g.id)}
                >
                  <span className="lb-item-name">{g.name}</span>
                  {g.isFunction && <span className="lb-fn-badge">fn</span>}
                </button>
              ))}
            </div>
          </div>

          {usages.length > 0 && (
            <div className="lb-section">
              <div className="lb-section-header">
                <span className="lb-section-title">Usages</span>
                <button type="button" className="lb-close-btn" onClick={this.handleCloseUsages} aria-label="Close usages">
                  ×
                </button>
              </div>
              <div className="lb-list">
                {usages.map((label, idx) => (
                  <button
                    key={`${label}-${idx}`}
                    type="button"
                    className="lb-item"
                    onClick={() => this.handleOpenUsage(idx)}
                  >
                    <span className="lb-item-name">{label}</span>
                  </button>
                ))}
              </div>
            </div>
          )}
        </aside>
      </div>
    );
  }
}

export default App
