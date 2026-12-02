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
