// LogicBlocks: Evolved Engine of the 2019 LogicBlocks Project
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

import { Component, createRef } from 'react'
import { LogicBlocks } from './LogicBlocks';
import './App.css'

class App extends Component {
  private readonly lb = new LogicBlocks();
  private readonly canvasRef = createRef<HTMLCanvasElement>()

  componentDidMount(): void {
    const canvas = this.canvasRef.current;
    if (!canvas) return;

    // LogicBlocks logs the failure itself; catching here keeps it from becoming an unhandled rejection.
    this.lb.initialize(canvas).catch(() => {});
  }

  componentWillUnmount(): void {
    this.lb.dispose();
  }

  render() {
    // No id: LogicBlocks assigns a unique one and passes that selector to the renderer.
    return <canvas ref={this.canvasRef}></canvas>
  }
}

export default App
