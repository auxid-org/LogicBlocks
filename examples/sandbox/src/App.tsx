import { Component, createRef } from 'react'
import { LogicBlocks } from './LogicBlocks';
import './App.css'

class App extends Component {
  private readonly lb = new LogicBlocks();
  private readonly canvasRef = createRef<HTMLCanvasElement>()

  componentDidMount(): void {
    const canvas = this.canvasRef.current;
    if (!canvas) return;

    this.lb.initialize(canvas);
  }

  componentWillUnmount(): void {
  }

  render() {
    return <canvas id="canvas" ref={this.canvasRef}></canvas>
  }
}

export default App
